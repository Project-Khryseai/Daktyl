#include <Arduino.h>
#include <math.h>
#include <string.h>
#include <Protocol.h>
#include "Pins.h"
#include "Storage.h"
#include "Output.h"
#include "Calibration.h"
#include "Input.h"
#include "Comm.h"

// Broadcast works immediately; replace with dongle's STA MAC for unicast later.
static constexpr uint8_t kDongleMac[6] = { 0x3C, 0x0F, 0x02, 0x6D, 0xED, 0xA8 };

// TX pacing: matches dongle's 250 ms dead-man timeout with room for 4 dropped frames.
static constexpr uint32_t kHeartbeatMs = 50;           // 20 Hz minimum
static constexpr uint32_t kContinuousThrottleMs = 10;  // 100 Hz cap for joy/trackpad

Output output;
Calibration cal;
Input input;
Comm comm;

static CalState last_cal_state = CalState::Idle;
static uint8_t last_cal_step = 0xFF;

static bool stream_live = false;
static uint32_t last_stream_ms = 0;
static uint32_t last_joy_print_ms = 0;
static float last_joy_x = 0.0f;
static float last_joy_y = 0.0f;

// ESP-NOW snapshot state
static InputSnapshot last_sent_snap = {};
static bool has_sent_snap = false;
static uint32_t last_tx_ms = 0;
static bool tx_paused = false;

// Synthesized per-touch tracking IDs (PS4Trackpad API only exposes press/down/xy)
static uint8_t tp_id[2] = { 0, 0 };
static uint8_t next_tp_id = 1;

static int16_t floatToI16(float v) {
  if (v > 1.0f) v = 1.0f;
  if (v < -1.0f) v = -1.0f;
  return static_cast<int16_t>(lroundf(v * 32767.0f));
}

static uint16_t clampU16(int v) {
  if (v < 0) return 0;
  if (v > 65535) return 65535;
  return static_cast<uint16_t>(v);
}

static void updateTrackpadIds(const TrackpadState& tp) {
  for (uint8_t i = 0; i < 2; ++i) {
    const TrackpadFinger& f = tp.fingers[i];
    if (!f.is_down) {
      tp_id[i] = 0;
    } else if (f.just_pressed || tp_id[i] == 0) {
      tp_id[i] = next_tp_id++;
      if (next_tp_id == 0) next_tp_id = 1;  // keep 0 reserved for "not down"
    }
  }
}

static InputSnapshot buildSnapshot() {
  InputSnapshot s{};
  s.buttons = static_cast<uint32_t>(input.getButtonMask());

  const JoyState& joy = input.getJoystick();
  s.joyX = floatToI16(joy.x);
  s.joyY = floatToI16(joy.y);

  // Cumulative 16-bit signed wrap handles deltas cleanly on the dongle.
  // 4 quadrature edges = 1 detent; +2 switches halfway between detents
  s.encCount[0] = static_cast<int16_t>((input.getEncoderTotal(EncId::Enc1) + 2) >> 2);
  s.encCount[1] = static_cast<int16_t>((input.getEncoderTotal(EncId::Enc2) + 2) >> 2);

  const TrackpadState& tp = input.getTrackpadState();
  updateTrackpadIds(tp);
  for (uint8_t i = 0; i < 2; ++i) {
    const TrackpadFinger& f = tp.fingers[i];
    if (f.is_down) {
      s.tpX[i] = clampU16(f.x);
      s.tpY[i] = clampU16(f.y);
      s.tpId[i] = tp_id[i];
      s.tpFlags |= static_cast<uint8_t>(1u << i);
    }
  }
  return s;
}

static void maybeSendSnapshot(uint32_t now_ms) {
  if (tx_paused || !comm.isReady()) return;

  InputSnapshot snap = buildSnapshot();

  const bool discrete_changed =
    !has_sent_snap || snap.buttons != last_sent_snap.buttons || snap.encCount[0] != last_sent_snap.encCount[0] || snap.encCount[1] != last_sent_snap.encCount[1];

  const bool continuous_changed =
    !has_sent_snap || snap.joyX != last_sent_snap.joyX || snap.joyY != last_sent_snap.joyY || snap.tpFlags != last_sent_snap.tpFlags || snap.tpX[0] != last_sent_snap.tpX[0] || snap.tpY[0] != last_sent_snap.tpY[0] || snap.tpX[1] != last_sent_snap.tpX[1] || snap.tpY[1] != last_sent_snap.tpY[1] || snap.tpId[0] != last_sent_snap.tpId[0] || snap.tpId[1] != last_sent_snap.tpId[1];

  const uint32_t elapsed = now_ms - last_tx_ms;
  const bool should_send =
    discrete_changed || (continuous_changed && elapsed >= kContinuousThrottleMs) || (elapsed >= kHeartbeatMs);

  if (!should_send) return;

  if (comm.sendSnapshot(snap)) {
    last_sent_snap = snap;
    has_sent_snap = true;
    last_tx_ms = now_ms;
  } else {
    // Back off 1 ms if ESP-NOW TX queue is momentarily full
    last_tx_ms = now_ms;
  }
}

static const char* stateName(CalState st) {
  switch (st) {
    case CalState::Idle: return "Idle";
    case CalState::SampleBaseline: return "SampleBaseline";
    case CalState::WaitPress: return "WaitPress";
    case CalState::WaitRelease: return "WaitRelease";
    case CalState::WaitRefChord: return "WaitRefChord";
    case CalState::WaitMidChord: return "WaitMidChord";
    case CalState::Done: return "Done";
    case CalState::Aborted: return "Aborted";
  }
  return "?";
}

static void printBinary(uint8_t val, uint8_t bits) {
  for (int8_t i = static_cast<int8_t>(bits) - 1; i >= 0; --i) {
    Serial.print((val >> i) & 1u);
  }
}

static void printCalTable(const storage::CalData& data) {
  Serial.println("\n[CAL TABLE]");
  uint16_t min_gap = 0xFFFF;
  for (size_t m = 0; m < storage::LADDER_STATE_COUNT; ++m) {
    Serial.printf("  mask %2u (", static_cast<unsigned>(m));
    printBinary(static_cast<uint8_t>(m), storage::LADDER_INPUT_COUNT);
    Serial.printf(") -> %4u mV  tol=+/-%2u mV\n",
                  static_cast<unsigned>(data.state_mv[m]),
                  static_cast<unsigned>(data.tolerance_mv[m]));
  }
  for (size_t m = 0; m < storage::LADDER_STATE_COUNT; ++m) {
    if (data.tolerance_mv[m] < min_gap) {
      min_gap = data.tolerance_mv[m];
    }
  }
  Serial.printf("  min tol: +/-%u mV | noise spread: %u mV\n",
                static_cast<unsigned>(min_gap),
                static_cast<unsigned>(data.noise_mv));
}

static void printHelp() {
  Serial.println("\nCommands:");
  Serial.println("  [s] Start calibration (pauses RF TX so dongle enters failsafe)");
  Serial.println("  [c] Clear NVS calibration");
  Serial.println("  [p] Print active calibration table");
  Serial.println("  [z] Re-zero joystick center (hands off stick)");
  Serial.println("  [r] Reset encoder totals (debug only)");
  Serial.println("  [m] Toggle live ladder + joystick stream (250 ms)");
  Serial.println("  [x] Toggle ESP-NOW TX pause (tests dongle 250 ms dead-man)");
  Serial.println("  [t] Print ESP-NOW TX counters");
  Serial.println("  [h] Help");
}

static void loadCalFromNvs() {
  storage::CalData loaded = {};
  if (storage::loadCalibration(loaded)) {
    input.setCalibration(loaded);
    Serial.println("[NVS] Loaded calibration.");
    printCalTable(loaded);
  } else {
    input.clearCalibration();
    Serial.println("[NVS] No calibration found (digital/enc/joy still work; send 's' to calibrate ladder).");
  }
}

static void printButtonEvent(uint8_t pressed, uint8_t released) {
  const uint8_t mask = input.getButtonMask();
  Serial.print("[BTN] mask=");
  printBinary(mask, 8);
  Serial.printf(" (0x%02X)", mask);

  if (pressed) {
    Serial.print("  +:");
    printBinary(pressed, 8);
  }
  if (released) {
    Serial.print("  -:");
    printBinary(released, 8);
  }

  Serial.print("  [");
  if (input.isDown(Input::BTN_JOY_SW)) Serial.print("JOY ");
  if (input.isDown(Input::BTN_ENC2_SW)) Serial.print("E2 ");
  if (input.isDown(Input::BTN_ENC1_SW)) Serial.print("E1 ");
  if (input.isDown(Input::BTN_SPDT)) Serial.print("SPDT ");
  Serial.printf("LAD=%2u]", static_cast<unsigned>(input.getLadderMask()));

  if (((pressed | released) & Input::LADDER_BITS) != 0 && input.hasCalibration()) {
    Serial.printf("  | %4u mV err=%2u %s",
                  static_cast<unsigned>(input.getLadderMv()),
                  static_cast<unsigned>(input.getLadderErrMv()),
                  input.isLadderInBand() ? "IN" : "OUT");
  }
  Serial.println();
}

static void handleSerial(uint32_t now_ms) {
  while (Serial.available()) {
    const char c = static_cast<char>(Serial.read());
    if (c == '\r' || c == '\n') continue;

    switch (c) {
      case 's':
      case 'S':
        if (!cal.isActive()) {
          stream_live = false;
          input.clearCalibration();
          last_cal_state = CalState::Idle;
          last_cal_step = 0xFF;
          cal.start(now_ms);
          Serial.println("\n[CAL] Started.");
        }
        break;

      case 'c':
      case 'C':
        if (!cal.isActive()) {
          storage::clearCalibration();
          input.clearCalibration();
          Serial.println("[NVS] Cleared calibration.");
        }
        break;

      case 'p':
      case 'P':
        loadCalFromNvs();
        break;

      case 'z':
      case 'Z':
        input.calibrateJoystickCenter();
        last_joy_x = 0.0f;
        last_joy_y = 0.0f;
        Serial.printf("[JOY] Re-centered: X=%u mV  Y=%u mV\n",
                      static_cast<unsigned>(input.getJoystick().x_mv),
                      static_cast<unsigned>(input.getJoystick().y_mv));
        break;

      case 'r':
      case 'R':
        input.resetEncoder(EncId::Enc1);
        input.resetEncoder(EncId::Enc2);
        Serial.println("[ENC] Totals reset to 0.");
        break;

      case 'm':
      case 'M':
        stream_live = !stream_live;
        Serial.printf("[MON] Live stream: %s\n", stream_live ? "ON" : "OFF");
        break;

      case 'x':
      case 'X':
        tx_paused = !tx_paused;
        Serial.printf("[COMM] TX %s\n", tx_paused ? "PAUSED" : "RESUMED");
        break;

      case 't':
      case 'T':
        Serial.printf("[COMM] ready=%d tx_ok=%lu tx_fail=%lu seq=%lu paused=%d ch=%u\n",
                      comm.isReady() ? 1 : 0,
                      static_cast<unsigned long>(comm.getTxOkCount()),
                      static_cast<unsigned long>(comm.getTxFailCount()),
                      static_cast<unsigned long>(comm.getSeq()),
                      tx_paused ? 1 : 0,
                      static_cast<unsigned>(protocol::ESP_NOW_CHANNEL));
        break;

      case 'h':
      case 'H':
        printHelp();
        break;

      default:
        break;
    }
  }
}

void setup() {
  Serial.begin(115200);
  delay(600);
  Serial.println("\n=== DAKTYL HMI ===");

  output.begin(
    { pins::PIN_RGB1_R, pins::PIN_RGB1_G, pins::PIN_RGB1_B },
    { pins::PIN_RGB2_R, pins::PIN_RGB2_G, pins::PIN_RGB2_B },
    pins::PIN_PIEZO);

  InputPins input_pins;
  input_pins.ladder_adc = pins::PIN_LADDER_ADC;
  input_pins.joy_x = pins::PIN_JOY_X;
  input_pins.joy_y = pins::PIN_JOY_Y;
  input_pins.joy_sw = pins::PIN_JOY_SW;
  input_pins.enc1_a = pins::PIN_ENC1_A;
  input_pins.enc1_b = pins::PIN_ENC1_B;
  input_pins.enc1_sw = pins::PIN_ENC1_SW;
  input_pins.enc2_a = pins::PIN_ENC2_A;
  input_pins.enc2_b = pins::PIN_ENC2_B;
  input_pins.enc2_sw = pins::PIN_ENC2_SW;
  input_pins.tp_sda = pins::PIN_SDA;
  input_pins.tp_scl = pins::PIN_SCL;
  input_pins.tp_i2c_hz = 400000;

  input.begin(input_pins);  // hands off joystick during boot
  cal.begin(pins::PIN_LADDER_ADC, output);

  const JoyState& j = input.getJoystick();
  Serial.printf("[JOY] Boot center: X=%u mV  Y=%u mV\n",
                static_cast<unsigned>(j.x_mv),
                static_cast<unsigned>(j.y_mv));

  if (comm.begin(kDongleMac)) {
    Serial.printf("[COMM] ESP-NOW ready on ch %u (snap=%u B)\n",
                  static_cast<unsigned>(protocol::ESP_NOW_CHANNEL),
                  static_cast<unsigned>(sizeof(InputSnapshot)));
  } else {
    Serial.println("[COMM] ESP-NOW init FAILED (running local-only)");
  }

  loadCalFromNvs();
  printHelp();
}

void loop() {
  const uint32_t now_ms = millis();
  output.update(now_ms);
  handleSerial(now_ms);

  if (cal.isActive()) {
    // Intentionally skip ESP-NOW TX while calibrating so dongle dead-man stays safe.
    const bool finished = cal.update(now_ms);
    const CalState st = cal.getState();
    const uint8_t step = cal.getStep();

    if (st != last_cal_state || step != last_cal_step) {
      last_cal_state = st;
      last_cal_step = step;
      Serial.printf("[CAL] state=%s  step=%u", stateName(st), static_cast<unsigned>(step));
      if (st == CalState::WaitMidChord) {
        Serial.print("  target_mask=");
        printBinary(cal.getMidRefMask(), storage::LADDER_INPUT_COUNT);
        Serial.print(" (lift 1 tactile at a time until Blue)");
      }
      Serial.println();
    }

    if (finished) {
      if (cal.succeeded()) {
        input.setCalibration(cal.getData());
        Serial.printf("[CAL] Done! fitted vref = %u mV\n",
                      static_cast<unsigned>(cal.getVrefMv()));
        printCalTable(cal.getData());
      } else {
        Serial.println("[CAL] Aborted.");
      }
    }
    return;
  }

  // Normal input polling + ESP-NOW snapshot streaming
  input.update(now_ms);
  maybeSendSnapshot(now_ms);

  StatusPacket st{};
  while (comm.popStatus(st)) {
    if (st.flags & protocol::STATUS_FLAG_RGB1) {
      output.setRgb({ st.rgb1[0], st.rgb1[1], st.rgb1[2] }, LedId::Rgb1);
    }
    if (st.flags & protocol::STATUS_FLAG_RGB2) {
      output.setRgb({ st.rgb2[0], st.rgb2[1], st.rgb2[2] }, LedId::Rgb2);
    }
    if (st.flags & protocol::STATUS_FLAG_BEEP) {
      if (st.beepFreqHz == 0 || st.beepMs == 0) {
        output.stopSound();
      } else {
        output.playTone(st.beepFreqHz, st.beepMs);
      }
    }
    if (st.flags & protocol::STATUS_FLAG_CALIBRATE) {
      stream_live = false;
          input.clearCalibration();
          last_cal_state = CalState::Idle;
          last_cal_step = 0xFF;
          cal.start(now_ms);
    }
  }

  const uint8_t pressed = input.getPressedMask();
  const uint8_t released = input.getReleasedMask();
  if (pressed != 0 || released != 0) {
    printButtonEvent(pressed, released);
  }

  const int16_t d1 = input.getEncoderDelta(EncId::Enc1);
  if (d1 != 0) {
    Serial.printf("[ENC1] delta=%+d  total=%ld\n",
                  d1, static_cast<long>(input.getEncoderTotal(EncId::Enc1)));
  }

  const int16_t d2 = input.getEncoderDelta(EncId::Enc2);
  if (d2 != 0) {
    Serial.printf("[ENC2] delta=%+d  total=%ld\n",
                  d2, static_cast<long>(input.getEncoderTotal(EncId::Enc2)));
  }

  const JoyState& joy = input.getJoystick();
  const bool back_to_center =
    ((joy.x == 0.0f && last_joy_x != 0.0f) || (joy.y == 0.0f && last_joy_y != 0.0f));
  const bool moved =
    (fabsf(joy.x - last_joy_x) >= 0.05f || fabsf(joy.y - last_joy_y) >= 0.05f);

  if ((back_to_center || moved) && (now_ms - last_joy_print_ms) >= 60) {
    last_joy_print_ms = now_ms;
    last_joy_x = joy.x;
    last_joy_y = joy.y;
    Serial.printf("[JOY] X=%+.2f (%4u mV)  Y=%+.2f (%4u mV)\n",
                  joy.x, static_cast<unsigned>(joy.x_mv),
                  joy.y, static_cast<unsigned>(joy.y_mv));
  }

  const TrackpadState& tp = input.getTrackpadState();
  if (tp.tapped) Serial.println("[TP] 1-finger TAP");
  if (tp.two_finger_tapped) Serial.println("[TP] 2-finger TAP");

  for (uint8_t i = 0; i < 2; ++i) {
    const TrackpadFinger& f = tp.fingers[i];
    if (f.just_pressed) {
      Serial.printf("[TP] F%u DOWN (%d, %d)\n", i, f.x, f.y);
    }
    if (f.just_released) {
      Serial.printf("[TP] F%u UP\n", i);
    }
  }

  if (tp.scroll_dx != 0 || tp.scroll_dy != 0) {
    Serial.printf("[TP] SCROLL (%+d, %+d) pinch=%.1f\n",
                  tp.scroll_dx, tp.scroll_dy, tp.pinch_dist);
  } else if (tp.touch_count == 1 && (tp.fingers[0].dx != 0 || tp.fingers[0].dy != 0)) {
    Serial.printf("[TP] MOVE (%d, %d) d=(%+d, %+d)\n",
                  tp.fingers[0].x, tp.fingers[0].y,
                  tp.fingers[0].dx, tp.fingers[0].dy);
  }

  if (stream_live && (now_ms - last_stream_ms) >= 250) {
    last_stream_ms = now_ms;
    Serial.printf("[LIVE] LAD=");
    printBinary(input.getLadderMask(), 5);
    Serial.printf(" (%4u mV err=%2u %s) | JOY=(%+.2f,%+.2f) (%4u,%4u mV)\n",
                  static_cast<unsigned>(input.getLadderMv()),
                  static_cast<unsigned>(input.getLadderErrMv()),
                  input.isLadderInBand() ? "IN" : "OUT",
                  joy.x, joy.y,
                  static_cast<unsigned>(joy.x_mv),
                  static_cast<unsigned>(joy.y_mv));
  }
}