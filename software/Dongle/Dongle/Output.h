#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include "Engine.h"

struct LogRing {
  static constexpr size_t CAP = 12;
  char lines[CAP][64] = {};
  uint32_t seq = 0;

  void push(const char* s) {
    strncpy(lines[seq % CAP], s, 63);
    lines[seq % CAP][63] = '\0';
    ++seq;
  }
};

// Pin assignments for optional local buses on the ESP32-S3 dongle.
// Leave pins at -1 to keep a bus disabled until wired.
struct OutputConfig {
  int8_t i2c_sda = -1;
  int8_t i2c_scl = -1;
  uint32_t i2c_hz = 400000;
  uint16_t i2c_timeout_ms = 5;

  int8_t uart0_rx = -1;  // engine uartIdx=0 -> Serial1
  int8_t uart0_tx = -1;
  uint32_t uart0_baud = 115200;

  int8_t uart1_rx = -1;  // engine uartIdx=1 -> Serial2
  int8_t uart1_tx = -1;
  uint32_t uart1_baud = 115200;

  // 0 = unrestricted; non-zero = bitmask allowlist for GPIO_MODE / GPIO_SET / GPIO_READ.
  // Prevents layouts from accidentally driving onboard LCD, SD, USB, or bus pins.
  uint64_t allowed_gpio_mask = 0;
};

class Output {
private:
  struct PendingTap {
    uint16_t keycode = 0;
    uint32_t release_ms = 0;
    bool active = false;
  };

  static constexpr size_t MAX_PENDING_TAPS = 8;
  static constexpr uint32_t TAP_HOLD_MS = 10;

  // Tracked 6KRO keyboard state (supports keycode = (mods << 8) | hidUsageId)
  uint8_t _kbd_mods = 0;
  uint8_t _kbd_keys[6] = {};
  PendingTap _taps[MAX_PENDING_TAPS]{};

  uint8_t _last_mouse_btns = 0;
  uint16_t _last_consumer = 0;
  uint32_t _last_log_ms = 0;

  bool _i2c_ready = false;
  bool _uart_ready[2] = { false, false };
  uint64_t _output_pin_mask = 0;    // tracks GPIOs configured as output for safeOutputs()
  uint64_t _allowed_gpio_mask = 0;  // 0 = unrestricted; else allowlist bitmask

  bool _config_mode = false;
  bool _live_hid = false;
  bool _live_phys = false;
  LogRing _hid_log;
  LogRing _phys_log;

  bool (*_send_status)(const void* data, size_t len) = nullptr;
  void halHidMouseMove(int16_t dx, int16_t dy);
  void halHidMouseScroll(int16_t wheel, int16_t hwheel);
  void halHidMouseBtn(daktyl::Op op, uint8_t btnMask);
  void halHidMedia(uint16_t usage);
  void halHmiLed(uint8_t flags, uint8_t r, uint8_t g, uint8_t b);
  void halHmiBeep(uint16_t freqHz, uint16_t durationMs);

  void sendKbdReport();
  void keyDown(uint16_t keycode);
  void keyUp(uint16_t keycode);
  void keyTap(uint16_t keycode, uint32_t now_ms);

  // HAL trampoline handlers
  bool isPinAllowed(uint8_t pin) const;
  void halGpioMode(uint8_t pin, int32_t mode);
  void halGpioSet(uint8_t pin, bool level);
  int32_t halGpioRead(uint8_t pin);
  bool halI2cWrite(uint8_t addr, const uint8_t* data, uint16_t len);
  bool halI2cReadReg(uint8_t addr, bool use_reg, uint8_t reg, uint8_t* out, uint8_t len);
  void halUartWrite(uint8_t idx, const uint8_t* data, uint16_t len);
  int32_t halUartReadByte(uint8_t idx);
  void halHidKey(daktyl::Op op, uint16_t keycode);
  void halSafeOutputs();
  void halLogReg(uint8_t channel, uint16_t reg, int32_t value, bool valid);

public:
  void begin(const OutputConfig& cfg = OutputConfig{});
  daktyl::Hal makeHal();

  void releaseAll();
  void tick(uint32_t now_ms, bool connected, uint8_t layer_mask,
            uint32_t rx, uint32_t dropped);

  void setConfigGating(bool config_mode, bool live_hid, bool live_phys);
  const LogRing& getHidLog() const {
    return _hid_log;
  }
  const LogRing& getPhysLog() const {
    return _phys_log;
  }
  void setStatusSender(bool (*fn)(const void* data, size_t len)) { _send_status = fn; }
};
