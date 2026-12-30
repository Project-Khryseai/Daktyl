#include <Arduino.h>
#include <Wire.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>
#include <USBHIDConsumerControl.h>
#include <stdio.h>
#include <string.h>
#include "Output.h"

static USBHIDKeyboard s_kbd;
static USBHIDMouse s_mouse;
static USBHIDConsumerControl s_consumer;
static Output* s_instance = nullptr;

static HardwareSerial* uartForIdx(uint8_t idx) {
  if (idx == 0) return &Serial1;
  if (idx == 1) return &Serial2;
  return nullptr;
}

static bool isOutputMode(int32_t mode) {
  if (mode == OUTPUT) return true;
#ifdef OUTPUT_OPEN_DRAIN
  if (mode == OUTPUT_OPEN_DRAIN) return true;
#endif
  return false;
}

void Output::begin(const OutputConfig& cfg) {
  s_instance = this;
  _allowed_gpio_mask = cfg.allowed_gpio_mask;

  s_kbd.begin();
  s_mouse.begin();
  s_consumer.begin();
  USB.begin();

  if (cfg.i2c_sda >= 0 && cfg.i2c_scl >= 0) {
    _i2c_ready = Wire.begin(cfg.i2c_sda, cfg.i2c_scl, cfg.i2c_hz);
    Wire.setTimeOut(cfg.i2c_timeout_ms);
    Serial.printf("[Out ] I2C sda=%d scl=%d hz=%lu ready=%d\n",
                  cfg.i2c_sda, cfg.i2c_scl,
                  static_cast<unsigned long>(cfg.i2c_hz), _i2c_ready ? 1 : 0);
  }

  if (cfg.uart0_rx >= 0 || cfg.uart0_tx >= 0) {
    Serial1.begin(cfg.uart0_baud, SERIAL_8N1, cfg.uart0_rx, cfg.uart0_tx);
    _uart_ready[0] = true;
    Serial.printf("[Out ] UART0 (Serial1) rx=%d tx=%d baud=%lu\n",
                  cfg.uart0_rx, cfg.uart0_tx, static_cast<unsigned long>(cfg.uart0_baud));
  }

  if (cfg.uart1_rx >= 0 || cfg.uart1_tx >= 0) {
    Serial2.begin(cfg.uart1_baud, SERIAL_8N1, cfg.uart1_rx, cfg.uart1_tx);
    _uart_ready[1] = true;
    Serial.printf("[Out ] UART1 (Serial2) rx=%d tx=%d baud=%lu\n",
                  cfg.uart1_rx, cfg.uart1_tx, static_cast<unsigned long>(cfg.uart1_baud));
  }

  if (_allowed_gpio_mask != 0) {
    Serial.printf("[Out ] GPIO allowlist mask=0x%016llX\n",
                  static_cast<unsigned long long>(_allowed_gpio_mask));
  }
}

daktyl::Hal Output::makeHal() {
  s_instance = this;
  daktyl::Hal h{};
  h.gpioMode = [](uint8_t pin, int32_t mode) {
    if (s_instance) s_instance->halGpioMode(pin, mode);
  };
  h.gpioSet = [](uint8_t pin, bool level) {
    if (s_instance) s_instance->halGpioSet(pin, level);
  };
  h.gpioRead = [](uint8_t pin) -> int32_t {
    return s_instance ? s_instance->halGpioRead(pin) : 0;
  };
  h.i2cWrite = [](uint8_t a, const uint8_t* d, uint16_t l) -> bool {
    return s_instance ? s_instance->halI2cWrite(a, d, l) : false;
  };
  h.i2cReadReg = [](uint8_t a, bool u, uint8_t r, uint8_t* o, uint8_t l) -> bool {
    return s_instance ? s_instance->halI2cReadReg(a, u, r, o, l) : false;
  };
  h.uartWrite = [](uint8_t i, const uint8_t* d, uint16_t l) {
    if (s_instance) s_instance->halUartWrite(i, d, l);
  };
  h.uartReadByte = [](uint8_t i) -> int32_t {
    return s_instance ? s_instance->halUartReadByte(i) : -1;
  };
  h.hidKey = [](daktyl::Op op, uint16_t k) {
    if (s_instance) s_instance->halHidKey(op, k);
  };
  h.hidReleaseAll = []() {
    if (s_instance) s_instance->releaseAll();
  };
  h.safeOutputs = []() {
    if (s_instance) s_instance->halSafeOutputs();
  };
  h.logReg = [](uint8_t c, uint16_t r, int32_t v, bool ok) {
    if (s_instance) s_instance->halLogReg(c, r, v, ok);
  };
  h.hidMouseMove = [](int16_t dx, int16_t dy) {
    if (s_instance) s_instance->halHidMouseMove(dx, dy);
  };
  h.hidMouseScroll = [](int16_t w, int16_t hw) {
    if (s_instance) s_instance->halHidMouseScroll(w, hw);
  };
  h.hidMouseBtn = [](daktyl::Op op, uint8_t m) {
    if (s_instance) s_instance->halHidMouseBtn(op, m);
  };
  h.hidMedia = [](uint16_t u) {
    if (s_instance) s_instance->halHidMedia(u);
  };
  h.hmiLed = [](uint8_t f, uint8_t r, uint8_t g, uint8_t b) {
    if (s_instance) s_instance->halHmiLed(f, r, g, b);
  };
  h.hmiBeep = [](uint16_t f, uint16_t ms) {
    if (s_instance) s_instance->halHmiBeep(f, ms);
  };
  return h;
}

void Output::sendKbdReport() {
  bool all_zero = (_kbd_mods == 0);
  for (size_t i = 0; i < 6; ++i) {
    if (_kbd_keys[i] != 0) {
      all_zero = false;
      break;
    }
  }
  if (all_zero) {
    s_kbd.releaseAll();
    return;
  }

  KeyReport report{};
  report.modifiers = _kbd_mods;
  report.reserved = 0;
  memcpy(report.keys, _kbd_keys, 6);
  s_kbd.sendReport(&report);
}

void Output::keyDown(uint16_t keycode) {
  const uint8_t mods = static_cast<uint8_t>((keycode >> 8) & 0xFFu);
  const uint8_t usage = static_cast<uint8_t>(keycode & 0xFFu);
  _kbd_mods |= mods;
  if (usage != 0) {
    bool present = false;
    int empty = -1;
    for (int i = 0; i < 6; ++i) {
      if (_kbd_keys[i] == usage) {
        present = true;
        break;
      }
      if (_kbd_keys[i] == 0 && empty < 0) empty = i;
    }
    if (!present && empty >= 0) {
      _kbd_keys[empty] = usage;
    }
  }
  sendKbdReport();
}

void Output::keyUp(uint16_t keycode) {
  const uint8_t mods = static_cast<uint8_t>((keycode >> 8) & 0xFFu);
  const uint8_t usage = static_cast<uint8_t>(keycode & 0xFFu);
  _kbd_mods &= static_cast<uint8_t>(~mods);
  if (usage != 0) {
    for (int i = 0; i < 6; ++i) {
      if (_kbd_keys[i] == usage) {
        _kbd_keys[i] = 0;
      }
    }
  }
  sendKbdReport();
}

void Output::keyTap(uint16_t keycode, uint32_t now_ms) {
  // If the same key is already mid-tap, release it first so the second tap registers.
  int free_slot = -1;
  for (size_t i = 0; i < MAX_PENDING_TAPS; ++i) {
    if (_taps[i].active && _taps[i].keycode == keycode) {
      keyUp(keycode);
      _taps[i].active = false;
      free_slot = static_cast<int>(i);
      break;
    }
    if (!_taps[i].active && free_slot < 0) {
      free_slot = static_cast<int>(i);
    }
  }

  keyDown(keycode);
  if (free_slot >= 0) {
    _taps[free_slot].keycode = keycode;
    _taps[free_slot].release_ms = now_ms + TAP_HOLD_MS;
    _taps[free_slot].active = true;
  } else {
    keyUp(keycode);  // fallback if all 8 tap slots are busy
  }
}

void Output::halHidKey(daktyl::Op op, uint16_t keycode) {
  const char* name = (op == daktyl::Op::HID_KEY_DOWN)  ? "DOWN"
                     : (op == daktyl::Op::HID_KEY_UP)  ? "UP"
                     : (op == daktyl::Op::HID_KEY_TAP) ? "TAP"
                                                       : "?";
  char buf[64];
  snprintf(buf, sizeof(buf), "%s KBD %s k=0x%04X",
           (_config_mode && !_live_hid) ? "DRY" : "LIVE", name, keycode);
  _hid_log.push(buf);
  if (_config_mode && !_live_hid) return;

  switch (op) {
    case daktyl::Op::HID_KEY_DOWN: keyDown(keycode); break;
    case daktyl::Op::HID_KEY_UP: keyUp(keycode); break;
    case daktyl::Op::HID_KEY_TAP: keyTap(keycode, millis()); break;
    default: break;
  }
}

bool Output::isPinAllowed(uint8_t pin) const {
  if (_allowed_gpio_mask == 0) return true;
  return (pin < 64) && ((_allowed_gpio_mask & (1ULL << pin)) != 0);
}

void Output::halGpioMode(uint8_t pin, int32_t mode) {
  if (!isPinAllowed(pin)) {
    char buf[64];
    snprintf(buf, sizeof(buf), "BLK GMOD p=%u", pin);
    _phys_log.push(buf);
    Serial.printf("[WARN] blocked GPIO_MODE on pin %u (not in allowlist)\n", pin);
    return;
  }

  char buf[64];
  snprintf(buf, sizeof(buf), "%s GMOD p=%u m=%ld",
           (_config_mode && !_live_phys) ? "DRY" : "LIVE",
           pin, static_cast<long>(mode));
  _phys_log.push(buf);
  if (_config_mode && !_live_phys) return;

  pinMode(pin, static_cast<uint8_t>(mode));
  if (pin < 64) {
    if (isOutputMode(mode)) {
      _output_pin_mask |= (1ULL << pin);
    } else {
      _output_pin_mask &= ~(1ULL << pin);
    }
  }
}

void Output::halGpioSet(uint8_t pin, bool level) {
  if (!isPinAllowed(pin)) {
    char buf[64];
    snprintf(buf, sizeof(buf), "BLK GSET p=%u", pin);
    _phys_log.push(buf);
    Serial.printf("[WARN] blocked GPIO_SET on pin %u (not in allowlist)\n", pin);
    return;
  }

  char buf[64];
  snprintf(buf, sizeof(buf), "%s GSET p=%u -> %s",
           (_config_mode && !_live_phys) ? "DRY" : "LIVE",
           pin, level ? "HIGH" : "LOW");
  _phys_log.push(buf);
  if (_config_mode && !_live_phys) return;

  digitalWrite(pin, level ? HIGH : LOW);
}

int32_t Output::halGpioRead(uint8_t pin) {
  if (!isPinAllowed(pin)) {
    char buf[64];
    snprintf(buf, sizeof(buf), "BLK GRD p=%u", pin);
    _phys_log.push(buf);
    Serial.printf("[WARN] blocked GPIO_READ on pin %u (not in allowlist)\n", pin);
    return 0;
  }
  return digitalRead(pin);
}

bool Output::halI2cWrite(uint8_t addr, const uint8_t* data, uint16_t len) {
  char buf[64];
  snprintf(buf, sizeof(buf), "%s I2CW 0x%02X len=%u",
           (_config_mode && !_live_phys) ? "DRY" : "LIVE", addr, len);
  _phys_log.push(buf);
  if (_config_mode && !_live_phys) return true;
  if (!_i2c_ready || !data || len == 0) return false;

  Wire.beginTransmission(addr);
  Wire.write(data, len);
  return Wire.endTransmission(true) == 0;
}

bool Output::halI2cReadReg(uint8_t addr, bool use_reg, uint8_t reg, uint8_t* out, uint8_t len) {
  if (!_i2c_ready || !out || len == 0) return false;
  if (_config_mode && !_live_phys) {
    char buf[64];
    snprintf(buf, sizeof(buf), "DRY I2CR 0x%02X r=0x%02X len=%u", addr, reg, len);
    _phys_log.push(buf);
    return false;
  }

  if (use_reg) {
    Wire.beginTransmission(addr);
    Wire.write(reg);
    if (Wire.endTransmission(false) != 0) return false;
  }

  const uint8_t got = Wire.requestFrom(addr, len, true);
  if (got != len) {
    while (Wire.available()) Wire.read();
    return false;
  }
  for (uint8_t i = 0; i < len; ++i) {
    int b = Wire.read();
    if (b < 0) return false;
    out[i] = static_cast<uint8_t>(b);
  }
  return true;
}

void Output::halUartWrite(uint8_t idx, const uint8_t* data, uint16_t len) {
  char buf[64];
  snprintf(buf, sizeof(buf), "%s UART%u len=%u",
           (_config_mode && !_live_phys) ? "DRY" : "LIVE", idx, len);
  _phys_log.push(buf);
  if (_config_mode && !_live_phys) return;
  if (idx >= 2 || !_uart_ready[idx] || !data || len == 0) return;

  HardwareSerial* port = uartForIdx(idx);
  if (port) port->write(data, len);
}

int32_t Output::halUartReadByte(uint8_t idx) {
  if (idx >= 2 || !_uart_ready[idx]) return -1;
  HardwareSerial* port = uartForIdx(idx);
  if (!port || port->available() <= 0) return -1;
  return port->read();
}

void Output::halSafeOutputs() {
  _phys_log.push("SAFE dead-man outputs LOW");
  if (_config_mode && !_live_phys) return;

  for (uint8_t pin = 0; pin < 64; ++pin) {
    if (_output_pin_mask & (1ULL << pin)) {
      digitalWrite(pin, LOW);
    }
  }
}

void Output::halLogReg(uint8_t channel, uint16_t reg, int32_t value, bool valid) {
  char buf[64];
  snprintf(buf, sizeof(buf), "REG ch=%u r%u=%ld v=%d",
           channel, reg, static_cast<long>(value), valid ? 1 : 0);
  _phys_log.push(buf);
  Serial.printf("[LOG ] %s\n", buf);
}

void Output::releaseAll() {
  _kbd_mods = 0;
  memset(_kbd_keys, 0, sizeof(_kbd_keys));
  for (size_t i = 0; i < MAX_PENDING_TAPS; ++i) {
    _taps[i].active = false;
  }
  s_kbd.releaseAll();

  if (_last_mouse_btns != 0) {
    if (_last_mouse_btns & 0x01u) s_mouse.release(MOUSE_LEFT);
    if (_last_mouse_btns & 0x02u) s_mouse.release(MOUSE_RIGHT);
    if (_last_mouse_btns & 0x04u) s_mouse.release(MOUSE_MIDDLE);
    _last_mouse_btns = 0;
  }

  if (_last_consumer != 0) {
    s_consumer.release();
    _last_consumer = 0;
  }
}

void Output::tick(uint32_t now_ms, bool connected, uint8_t layer_mask,
                  uint32_t rx, uint32_t dropped) {
  // Drain finished non-blocking HID_KEY_TAP releases.
  for (size_t i = 0; i < MAX_PENDING_TAPS; ++i) {
    if (_taps[i].active && static_cast<int32_t>(now_ms - _taps[i].release_ms) >= 0) {
      _taps[i].active = false;
      if (!_config_mode || _live_hid) {
        keyUp(_taps[i].keycode);
      }
    }
  }

  if (static_cast<uint32_t>(now_ms - _last_log_ms) >= 1000) {
    _last_log_ms = now_ms;
    Serial.printf("[Status] link=%s layers=0x%02X rx=%lu drop=%lu\n",
                  connected ? "OK" : "LOST", layer_mask,
                  static_cast<unsigned long>(rx), static_cast<unsigned long>(dropped));
  }
}

void Output::setConfigGating(bool config_mode, bool live_hid, bool live_phys) {
  const bool was_hid = !_config_mode || _live_hid;
  const bool now_hid = !config_mode || live_hid;
  _config_mode = config_mode;
  _live_hid = live_hid;
  _live_phys = live_phys;
  if (was_hid && !now_hid) releaseAll();
}

void Output::halHidMouseMove(int16_t dx, int16_t dy) {
  if (_config_mode && !_live_hid) return;
  auto clamp8 = [](int16_t v) -> int8_t {
    return v > 127 ? 127 : (v < -127 ? -127 : static_cast<int8_t>(v));
  };
  s_mouse.move(clamp8(dx), clamp8(dy), 0, 0);
}

void Output::halHidMouseScroll(int16_t wheel, int16_t hwheel) {
  if (_config_mode && !_live_hid) return;
  auto clamp8 = [](int16_t v) -> int8_t {
    return v > 127 ? 127 : (v < -127 ? -127 : static_cast<int8_t>(v));
  };
  s_mouse.move(0, 0, clamp8(wheel), clamp8(hwheel));
}

void Output::halHidMouseBtn(daktyl::Op op, uint8_t btnMask) {
  if (_config_mode && !_live_hid) return;
  uint8_t b = 0;
  if (btnMask & 0x01u) b |= MOUSE_LEFT;
  if (btnMask & 0x02u) b |= MOUSE_RIGHT;
  if (btnMask & 0x04u) b |= MOUSE_MIDDLE;
  if (op == daktyl::Op::HID_MOUSE_DOWN) {
    s_mouse.press(b);
    _last_mouse_btns |= b;
  }
  if (op == daktyl::Op::HID_MOUSE_UP) {
    s_mouse.release(b);
    _last_mouse_btns &= static_cast<uint8_t>(~b);
  }
  if (op == daktyl::Op::HID_MOUSE_CLICK) { s_mouse.click(b); }
}

void Output::halHidMedia(uint16_t usage) {
  if (_config_mode && !_live_hid) return;
  s_consumer.press(usage);
  s_consumer.release();
}

void Output::halHmiLed(uint8_t /*flags*/, uint8_t r, uint8_t g, uint8_t b) {
  if (_config_mode && !_live_phys) return;
  if (!_send_status) return;
  StatusPacket pkt{};
  pkt.flags = protocol::STATUS_FLAG_RGB2;  // user LED only; RGB1 is reserved for layout color
  pkt.rgb2[0] = r;
  pkt.rgb2[1] = g;
  pkt.rgb2[2] = b;
  _send_status(&pkt, sizeof(pkt));
}

void Output::halHmiBeep(uint16_t freqHz, uint16_t durationMs) {
  if (_config_mode && !_live_phys) return;
  if (!_send_status) return;
  StatusPacket pkt{};
  pkt.flags = protocol::STATUS_FLAG_BEEP;
  pkt.beepFreqHz = freqHz;
  pkt.beepMs = durationMs;
  _send_status(&pkt, sizeof(pkt));
}