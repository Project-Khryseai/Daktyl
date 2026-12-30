#include <Arduino.h>
#include <WiFi.h>
#include <initializer_list>
#include <string.h>
#include <Protocol.h>
#include <LayoutFormat.h>
#include <seqTracker.h>
#include "Comm.h"
#include "Engine.h"
#include "Output.h"
#include "LayoutStore.h"
#include "ConfigServer.h"
SET_LOOP_TASK_STACK_SIZE(16 * 1024);  // LayoutImage copies are ~4.7 KB each

namespace {

// Predefined exposed header pins for Waveshare ESP32-S3-GEEK:
//   I2C  connector (4-pin): GND, 3V3, SDA=GPIO16, SCL=GPIO17
//   UART connector (3-pin): RX=GPIO44, GND, TX=GPIO43 (mapped to Serial1)
//   GPIO connector (3-pin): GPIO6, GPIO13, GPIO14
namespace geek_pins {
constexpr int8_t I2C_SDA = 16;
constexpr int8_t I2C_SCL = 17;
constexpr int8_t UART_RX = 44;  // U0RXD — bound to Serial1 (RX<-device TX)
constexpr int8_t UART_TX = 43;  // U0TXD — emits brief ROM boot log on reset
constexpr uint8_t GPIO_6 = 6;
constexpr uint8_t GPIO_13 = 13;
constexpr uint8_t GPIO_14 = 14;
constexpr uint64_t ALLOWED_GPIO_MASK =
  (1ULL << GPIO_6) | (1ULL << GPIO_13) | (1ULL << GPIO_14);
}  // namespace geek_pins

// HMI button bit assignments (matches HMI/Storage.h calibration order):
//   bit 0 = SPDT (SW5), bits 1..4 = SW4..SW1, bits 5..7 = ENC1_SW, ENC2_SW, JOY_SW
namespace hmi_btn {
constexpr uint16_t SPDT = 0;
constexpr uint16_t SW4 = 1;
constexpr uint16_t SW3 = 2;
constexpr uint16_t SW2 = 3;
constexpr uint16_t SW1 = 4;
constexpr uint16_t ENC1_SW = 5;
constexpr uint16_t ENC2_SW = 6;
constexpr uint16_t JOY_SW = 7;
}  // namespace hmi_btn

OutputConfig makeOutputConfig() {
  OutputConfig cfg{};
  cfg.i2c_sda = geek_pins::I2C_SDA;
  cfg.i2c_scl = geek_pins::I2C_SCL;
  cfg.i2c_hz = 400000;
  cfg.i2c_timeout_ms = 5;

  cfg.uart0_rx = geek_pins::UART_RX;
  cfg.uart0_tx = geek_pins::UART_TX;
  cfg.uart0_baud = 115200;

  // uart1_* stays -1 (only one UART connector is exposed on the board).
  cfg.allowed_gpio_mask = geek_pins::ALLOWED_GPIO_MASK;
  return cfg;
}

Comm gComm;
Output gOutput;
protocol::SeqTracker gSeqTracker(daktyl::DEADMAN_TIMEOUT_MS);
daktyl::Engine gEngine(gOutput.makeHal());
daktyl::Layout gLayout{};            // static/global — keep off loopTask's 8 KB stack
daktyl::LayoutImage gLayoutImage{};  // static/global — 4756 B NVS scratch envelope
daktyl::LayoutStore gLayoutStore;
const char* gLayoutSource = "DEFAULT";
uint32_t gLastTickMs = 0;
uint8_t s_activeLayout = 0;
uint32_t gLastButtons = 0;

void addHook(daktyl::Layout& l, uint8_t layer, daktyl::Trigger trig,
             uint16_t arg, std::initializer_list<daktyl::Step> steps) {
  if (l.hookCount >= daktyl::MAX_HOOKS || l.stepCount + steps.size() > daktyl::MAX_STEPS) {
    Serial.println("[ERR ] layout capacity exceeded");
    return;
  }
  daktyl::HookDef& h = l.hooks[l.hookCount++];
  h.layer = layer;
  h.trigger = trig;
  h.triggerArg = arg;
  h.stepOffset = l.stepCount;
  h.stepCount = static_cast<uint16_t>(steps.size());
  for (const daktyl::Step& s : steps) {
    l.steps[l.stepCount++] = s;
  }
}

// Safe starter layout (HID-only; no GPIO pins driven until bound explicitly).
void buildDefaultLayout(daktyl::Layout& l) {
  memset(&l, 0, sizeof(l));

  // SPDT (bit 0): momentary shift into Layer 1
  addHook(l, 0, daktyl::Trigger::PRESS, hmi_btn::SPDT, { { daktyl::Op::LAYER_SET, 0, 1, 0, 0, 0 } });
  addHook(l, 0, daktyl::Trigger::RELEASE, hmi_btn::SPDT, { { daktyl::Op::LAYER_CLEAR, 0, 1, 0, 0, 0 } });

  // SW1 (bit 4): HID usage 0x04 ('a') on Layer 0, 0x05 ('b') on Layer 1
  addHook(l, 0, daktyl::Trigger::PRESS, hmi_btn::SW1, { { daktyl::Op::HID_KEY_DOWN, 0, 0x04, 0, 0, 0 } });
  addHook(l, 0, daktyl::Trigger::RELEASE, hmi_btn::SW1, { { daktyl::Op::HID_KEY_UP, 0, 0x04, 0, 0, 0 } });
  addHook(l, 1, daktyl::Trigger::PRESS, hmi_btn::SW1, { { daktyl::Op::HID_KEY_DOWN, 0, 0x05, 0, 0, 0 } });
  addHook(l, 1, daktyl::Trigger::RELEASE, hmi_btn::SW1, { { daktyl::Op::HID_KEY_UP, 0, 0x05, 0, 0, 0 } });

  // SW2 (bit 3): tap 'c', wait 500 ms, tap 'd'; early release cancels 'd' via STOP_HOOK
  addHook(l, 0, daktyl::Trigger::PRESS, hmi_btn::SW2, {
                                                        { daktyl::Op::HID_KEY_TAP, 0, 0x06, 0, 0, 0 },  // 'c'
                                                        { daktyl::Op::WAIT_MS, 0, 0, 0, 0, 500 },
                                                        { daktyl::Op::HID_KEY_TAP, 0, 0x07, 0, 0, 0 },  // 'd'
                                                      });
  addHook(l, 0, daktyl::Trigger::RELEASE, hmi_btn::SW2, {
                                                          { daktyl::Op::STOP_HOOK, daktyl::FLAG_STOP_MATCH_PRESS, 0, 0, 0, 0 },
                                                        });
}

// Alternate HID-only layout for verifying NVS persistence across power cycles.
void buildAltLayout(daktyl::Layout& l) {
  memset(&l, 0, sizeof(l));

  // SPDT (bit 0): momentary shift into Layer 1
  addHook(l, 0, daktyl::Trigger::PRESS, hmi_btn::SPDT, { { daktyl::Op::LAYER_SET, 0, 1, 0, 0, 0 } });
  addHook(l, 0, daktyl::Trigger::RELEASE, hmi_btn::SPDT, { { daktyl::Op::LAYER_CLEAR, 0, 1, 0, 0, 0 } });

  // SW1 (bit 4): HID usage 0x1B ('x') on Layer 0, 0x1C ('y') on Layer 1
  addHook(l, 0, daktyl::Trigger::PRESS, hmi_btn::SW1, { { daktyl::Op::HID_KEY_DOWN, 0, 0x1B, 0, 0, 0 } });
  addHook(l, 0, daktyl::Trigger::RELEASE, hmi_btn::SW1, { { daktyl::Op::HID_KEY_UP, 0, 0x1B, 0, 0, 0 } });
  addHook(l, 1, daktyl::Trigger::PRESS, hmi_btn::SW1, { { daktyl::Op::HID_KEY_DOWN, 0, 0x1C, 0, 0, 0 } });
  addHook(l, 1, daktyl::Trigger::RELEASE, hmi_btn::SW1, { { daktyl::Op::HID_KEY_UP, 0, 0x1C, 0, 0, 0 } });

  // SW2 (bit 3): tap 'z' (0x1D)
  addHook(l, 0, daktyl::Trigger::PRESS, hmi_btn::SW2, {
                                                        { daktyl::Op::HID_KEY_TAP, 0, 0x1D, 0, 0, 0 },
                                                      });
}

const char* trigName(daktyl::Trigger t) {
  switch (t) {
    case daktyl::Trigger::PRESS: return "PRESS";
    case daktyl::Trigger::RELEASE: return "RELEASE";
    case daktyl::Trigger::PERIODIC: return "PERIODIC";
  }
  return "?";
}

const char* btnLabel(uint16_t id) {
  switch (id) {
    case hmi_btn::SPDT: return "SPDT";
    case hmi_btn::SW4: return "SW4";
    case hmi_btn::SW3: return "SW3";
    case hmi_btn::SW2: return "SW2";
    case hmi_btn::SW1: return "SW1";
    case hmi_btn::ENC1_SW: return "ENC1_SW";
    case hmi_btn::ENC2_SW: return "ENC2_SW";
    case hmi_btn::JOY_SW: return "JOY_SW";
    default: return "BTN";
  }
}

void printStaMac() {
  uint8_t mac[6]{};
  WiFi.macAddress(mac);
  Serial.printf("[MAC ] STA %02X:%02X:%02X:%02X:%02X:%02X  |  HMI kDongleMac: { 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X, 0x%02X }\n",
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5],
                mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

bool applyLayout(const daktyl::Layout& candidate, const char* source, uint32_t now) {
  if (!gEngine.loadLayout(candidate, now)) {
    Serial.printf("[ERR ] Engine rejected %s layout\n", source);
    return false;
  }
  gLayout = candidate;
  gLayoutSource = source;
  return true;
}

bool loadFromNvs(uint32_t now_ms) {
  s_activeLayout = gLayoutStore.firstUsedSlot();
  if (!gLayoutStore.loadSlot(s_activeLayout, gLayout)) {
    Serial.println("[STORE] Slot 0 empty or invalid");
    return false;
  }
  if (!gEngine.loadLayout(gLayout, now_ms)) {
    Serial.println("[STORE] Engine rejected slot 0 layout");
    return false;
  }
  gLayoutSource = "FLASH";
  return true;
}

void loadDefault(uint32_t now) {
  static daktyl::Layout s_def{};
  buildDefaultLayout(s_def);
  if (!applyLayout(s_def, "DEFAULT", now)) {
    Serial.println("[FATAL] default layout validation failed");
    while (true) delay(1000);
  }
}

size_t copyLogRing(const LogRing& ring, const char** out_ptrs, size_t max_lines) {
  const uint32_t seq = ring.seq;
  const uint32_t avail = (seq < LogRing::CAP) ? seq : static_cast<uint32_t>(LogRing::CAP);
  const size_t n = (avail < max_lines) ? avail : max_lines;
  const uint32_t start = seq - static_cast<uint32_t>(n);
  for (size_t i = 0; i < n; ++i) {
    out_ptrs[i] = ring.lines[(start + static_cast<uint32_t>(i)) % LogRing::CAP];
  }
  return n;
}

daktyl::ConfigHooks makeConfigHooks() {
  daktyl::ConfigHooks h{};
  h.allowed_gpio_mask = geek_pins::ALLOWED_GPIO_MASK;
  h.getLayout = []() -> const daktyl::Layout* {
    return &gLayout;
  };
  h.getStatus = []() -> daktyl::ConfigStatus {
    daktyl::ConfigStatus st{
      gSeqTracker.isConnected(),
      gEngine.deadmanFired(),
      gEngine.layerMask(),
      gSeqTracker.getAcceptedCount(),
      gSeqTracker.getDroppedCount(),
      gLayoutSource,
      gLastButtons,
    };
    for (uint8_t i = 0; i < daktyl::MAX_REGS; ++i) st.regs[i] = gEngine.reg(i);
    return st;
  };
  h.setGating = [](bool cfg, bool live_hid, bool live_phys) {
    gOutput.setConfigGating(cfg, live_hid, live_phys);
  };
  h.setApEnabled = [](bool enable, const char* ssid, const char* pass) {
    gComm.setConfigAp(enable, ssid, pass);
  };
  h.applyLayout = [](const daktyl::Layout& candidate, const char* source) -> bool {
    return applyLayout(candidate, source, millis());
  };
  h.saveNvs = []() -> daktyl::ConfigSaveResult {
    const auto& m = gLayoutStore.getMeta(s_activeLayout);
    daktyl::ConfigSaveResult sr{};
    sr.ok = gLayoutStore.saveSlot(s_activeLayout, gLayout, m.name, m.rgb);
    if (sr.ok) {
      daktyl::LayoutImage img{};
      img.magic = daktyl::LAYOUT_MAGIC;
      img.version = daktyl::LAYOUT_VERSION;
      img.layout = gLayout;
      sr.crc32 = daktyl::computeLayoutImageCrc(img);
    }
    return sr;
  };
  h.clearNvs = [](size_t* free_out) -> bool {
    if (free_out) *free_out = 0;
    return gLayoutStore.clearSlot(s_activeLayout);
  };
  h.reloadNvs = []() -> bool {
    return loadFromNvs(millis());
  };
  h.loadDefault = []() {
    loadDefault(millis());
  };
  h.readHidLog = [](const char** out_ptrs, size_t max_lines) -> size_t {
    return copyLogRing(gOutput.getHidLog(), out_ptrs, max_lines);
  };
  h.readPhysLog = [](const char** out_ptrs, size_t max_lines) -> size_t {
    return copyLogRing(gOutput.getPhysLog(), out_ptrs, max_lines);
  };
  h.saveSlot = [](uint8_t slot, const daktyl::Layout& lay, const char* name, const uint8_t rgb[3]) {
    daktyl::ConfigSaveResult sr{};
    sr.ok = gLayoutStore.saveSlot(slot, lay, name, rgb);
    if (sr.ok) {
      daktyl::LayoutImage img{};
      img.magic = daktyl::LAYOUT_MAGIC;
      img.version = daktyl::LAYOUT_VERSION;
      img.layout = lay;
      sr.crc32 = daktyl::computeLayoutImageCrc(img);
    }
    return sr;
  };
  h.clearSlot = [](uint8_t slot) {
    return gLayoutStore.clearSlot(slot);
  };
  h.writeLayoutsJson = [](char* dst, size_t cap) {
    size_t pos = 0;
    dst[pos++] = '[';
    for (uint8_t i = 0; i < daktyl::MAX_LAYOUT_SLOTS && pos + 80 < cap; ++i) {
      const auto& m = gLayoutStore.getMeta(i);
      if (i > 0) dst[pos++] = ',';
      pos += snprintf(dst + pos, cap - pos,
                      "{\"slot\":%u,\"used\":%s,\"name\":\"%s\",\"rgb\":[%u,%u,%u]}",
                      i, m.used ? "true" : "false", m.name, m.rgb[0], m.rgb[1], m.rgb[2]);
    }
    if (pos + 2 < cap) {
      dst[pos++] = ']';
      dst[pos] = '\0';
    }
  };
  h.triggerCalibrate = []() -> bool {
    StatusPacket pkt{};
    pkt.flags = protocol::STATUS_FLAG_CALIBRATE;
    return gComm.sendRaw(&pkt, sizeof(pkt));
  };
  h.saveSource = [](uint8_t slot, const String& text) -> bool {
    return gLayoutStore.saveSource(slot, text);
  };
  h.readSource = [](uint8_t slot) -> String {
    return gLayoutStore.loadSource(slot);
  };
  return h;
}

daktyl::ConfigServer gConfigServer(makeConfigHooks());

void printLayoutInfo() {
  Serial.printf("[LAY ] source=%s hooks=%u/%u steps=%u/%u blob=%u/%u link=%s layers=0x%02X cfg=%s\n",
                gLayoutSource,
                gLayout.hookCount, daktyl::MAX_HOOKS,
                gLayout.stepCount, daktyl::MAX_STEPS,
                gLayout.blobUsed, daktyl::MAX_BLOB_BYTES,
                gSeqTracker.isConnected() ? "OK" : "LOST",
                gEngine.layerMask(),
                gConfigServer.isEnabled() ? "ON" : "OFF");
  for (uint16_t i = 0; i < gLayout.hookCount; ++i) {
    const daktyl::HookDef& h = gLayout.hooks[i];
    if (h.trigger == daktyl::Trigger::PERIODIC) {
      Serial.printf("  #%u L%u PERIODIC %ums -> steps[%u..%u)\n",
                    i, h.layer, h.triggerArg, h.stepOffset,
                    static_cast<unsigned>(h.stepOffset + h.stepCount));
    } else {
      Serial.printf("  #%u L%u %s bit=%u (%s) -> steps[%u..%u)\n",
                    i, h.layer, trigName(h.trigger), h.triggerArg,
                    btnLabel(h.triggerArg), h.stepOffset,
                    static_cast<unsigned>(h.stepOffset + h.stepCount));
    }
  }
}

void printHelp() {
  Serial.println("\nCommands:");
  Serial.println("  [w] Toggle Config-mode Wi-Fi AP + WebUI (http://192.168.4.1/)");
  Serial.println("  [p] Print active layout summary");
  Serial.println("  [s] Save active layout to NVS");
  Serial.println("  [l] Reload layout from NVS");
  Serial.println("  [c] Clear saved layout from NVS");
  Serial.println("  [d] Load DEFAULT layout in RAM (SW1: a/b, SW2: c->d)");
  Serial.println("  [a] Load ALT test layout in RAM (SW1: x/y, SW2: z)");
  Serial.println("  [m] Print dongle STA MAC (for unicast HMI pairing)");
  Serial.println("  [h] Help");
}

void handleSerial(uint32_t now) {
  while (Serial.available() > 0) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') continue;

    switch (c) {
      case 'w':
      case 'W':
        gConfigServer.setEnabled(!gConfigServer.isEnabled());
        break;

      case 'p':
      case 'P':
        printLayoutInfo();
        break;

      case 's':
      case 'S':
        {
          const auto& m = gLayoutStore.getMeta(s_activeLayout);
          if (gLayoutStore.saveSlot(s_activeLayout, gLayout, m.name, m.rgb)) {
            Serial.printf("[STORE] Saved slot %u\n", s_activeLayout);
          } else {
            Serial.printf("[STORE] SAVE FAILED slot %u\n", s_activeLayout);
          }
          break;
        }
      case 'l':
      case 'L':
        if (!loadFromNvs(now)) {
          Serial.println("[STORE] keeping active layout");
        }
        break;

      case 'c':
      case 'C':
        {
          if (gLayoutStore.clearSlot(s_activeLayout)) {
            Serial.printf("[STORE] Cleared slot %u\n", s_activeLayout);
          } else {
            Serial.println("[STORE] clear FAILED");
          }
          break;
        }

      case 'd':
      case 'D':
        loadDefault(now);
        Serial.println("[LAY ] loaded DEFAULT in RAM (send 's' to persist)");
        break;

      case 'a':
      case 'A':
        {
          static daktyl::Layout s_alt{};
          buildAltLayout(s_alt);
          if (applyLayout(s_alt, "ALT", now)) {
            Serial.println("[LAY ] loaded ALT in RAM: SW1=x/y, SW2=z (send 's' to persist)");
          }
          break;
        }

      case 'm':
      case 'M':
        printStaMac();
        break;

      case 'h':
      case 'H':
      case '?':
        printHelp();
        break;

      default:
        break;
    }
  }
}

}  // namespace

// ---- System Layout Selector (ENC1 + ENC1_SW + RGB1) ----
struct LayoutMeta {
  const char* name;
  uint8_t r, g, b;
};

static constexpr LayoutMeta kLayoutCatalog[] = {
  { "BASE", 154, 11, 173 },   // slot 0: purple
  { "CAD", 0, 180, 255 },     // slot 1: cyan
  { "MEDIA", 34, 197, 94 },   // slot 2: green
  { "DEBUG", 245, 158, 11 },  // slot 3: amber
};
static constexpr uint8_t kLayoutCount = sizeof(kLayoutCatalog) / sizeof(kLayoutCatalog[0]);

static constexpr uint32_t kEnc1SwMask = (1u << 5);  // ENC1_SW bit in InputSnapshot::buttons
static constexpr uint32_t kConfigHoldMs = 1000u;    // hold duration to enter Config Mode


static uint8_t s_pendingLayout = 0;
static int16_t s_lastEnc1 = 0;
static bool s_enc1Init = false;
static bool s_enc1SwDown = false;
static bool s_enc1HoldFired = false;
static uint32_t s_enc1DownAtMs = 0;

static void sendRgb1(uint8_t r, uint8_t g, uint8_t b) {
  StatusPacket pkt{};
  pkt.flags = protocol::STATUS_FLAG_RGB1;
  pkt.rgb1[0] = r;
  pkt.rgb1[1] = g;
  pkt.rgb1[2] = b;
  gComm.sendRaw(&pkt, sizeof(pkt));
}

static void handleSystemEnc1(const InputSnapshot& snap, uint32_t nowMs) {
  if (!s_enc1Init) {
    s_lastEnc1 = snap.encCount[0];
    s_enc1Init = true;
    s_pendingLayout = s_activeLayout;
    const auto& m = gLayoutStore.getMeta(s_activeLayout);
    sendRgb1(m.rgb[0], m.rgb[1], m.rgb[2]);
    return;
  }

  // Rotation: preview next/prev used slot on RGB1
  int16_t delta = static_cast<int16_t>(snap.encCount[0] - s_lastEnc1);
  if (delta != 0) {
    s_lastEnc1 = snap.encCount[0];
    s_pendingLayout = gLayoutStore.nextUsedSlot(s_pendingLayout, delta > 0 ? 1 : -1);
    const auto& m = gLayoutStore.getMeta(s_pendingLayout);
    sendRgb1(m.rgb[0], m.rgb[1], m.rgb[2]);
    Serial.printf("[SYS] Preview slot %u (%s) RGB(%u,%u,%u)\n",
                  s_pendingLayout, m.name, m.rgb[0], m.rgb[1], m.rgb[2]);
  }

  // Button: short-press commits slot, 1s hold toggles Config Mode
  const bool down = (snap.buttons & kEnc1SwMask) != 0;
  if (down && !s_enc1SwDown) {
    s_enc1SwDown = true;
    s_enc1HoldFired = false;
    s_enc1DownAtMs = nowMs;
  } else if (down && s_enc1SwDown && !s_enc1HoldFired) {
    if ((nowMs - s_enc1DownAtMs) >= kConfigHoldMs) {
      s_enc1HoldFired = true;
      const bool nextCfg = !gConfigServer.isEnabled();
      gConfigServer.setEnabled(nextCfg);
      if (nextCfg) {
        sendRgb1(100, 100, 100);  // white = Config Mode ON
      } else {
        const auto& m = gLayoutStore.getMeta(s_activeLayout);
        sendRgb1(m.rgb[0], m.rgb[1], m.rgb[2]);
      }
      Serial.printf("[SYS] Config Mode %s\n", nextCfg ? "ON" : "OFF");
    }
  } else if (!down && s_enc1SwDown) {
    s_enc1SwDown = false;
    if (!s_enc1HoldFired && s_pendingLayout != s_activeLayout) {
      if (gLayoutStore.loadSlot(s_pendingLayout, gLayout)) {
        s_activeLayout = s_pendingLayout;
        gEngine.loadLayout(gLayout, nowMs);
        const auto& m = gLayoutStore.getMeta(s_activeLayout);
        sendRgb1(m.rgb[0], m.rgb[1], m.rgb[2]);
        Serial.printf("[SYS] Switched to slot %u (%s)\n", s_activeLayout, m.name);
      }
    }
  }
}


void setup() {
  Serial.begin(115200);
  delay(300);

  gLayoutStore.begin();

  gOutput.begin(makeOutputConfig());

  gOutput.setStatusSender([](const void* data, size_t len) -> bool {
    return gComm.sendRaw(data, len);
  });

  if (!gComm.begin()) {
    Serial.println("[FATAL] Comm::begin() failed");
  }
  printStaMac();

  gConfigServer.begin();

  const uint32_t now = millis();
  if (!loadFromNvs(now)) {
    loadDefault(now);
    Serial.println("[LAY ] using DEFAULT starter layout (SW1: a/b, SW2: c->d)");
  }

  gLastTickMs = now;
  printHelp();
  Serial.println("[Dongle] ready");
}

void loop() {
  const uint32_t now = millis();
  handleSerial(now);

  InputSnapshot snap{};
  uint8_t src_mac[6]{};
  while (gComm.popSnapshot(snap, src_mac)) {
    gComm.updatePeer(src_mac);
    if (gSeqTracker.accept(snap.seq, now)) {
      gLastButtons = snap.buttons;
      handleSystemEnc1(snap, now);
      gEngine.ingestSnapshot(snap, now);
    }
  }

  gSeqTracker.pollFailsafe(now);

  const uint32_t dt = now - gLastTickMs;
  if (dt >= 1) {
    gLastTickMs = now;
    gEngine.tick(dt, now);
  }

  gConfigServer.tick(now);

  gOutput.tick(now, gSeqTracker.isConnected(), gEngine.layerMask(),
               gSeqTracker.getAcceptedCount(), gSeqTracker.getDroppedCount());
}