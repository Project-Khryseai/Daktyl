#pragma once
#include <stddef.h>
#include <stdint.h>
#include "Storage.h"
#include <PS4Trackpad.h>

struct InputPins {
  uint8_t ladder_adc;  // GPIO 39 (input-only, ext. 22k pull-down)
  uint8_t joy_x;       // GPIO 34 (ADC1_CH6)
  uint8_t joy_y;       // GPIO 35 (ADC1_CH7)
  uint8_t joy_sw;      // GPIO 36 (input-only, ext. 10k pull-down, active-high)

  uint8_t enc1_a;   // GPIO 25 (INPUT_PULLUP)
  uint8_t enc1_b;   // GPIO 26 (INPUT_PULLUP)
  uint8_t enc1_sw;  // GPIO 23 (INPUT_PULLUP, active-low)

  uint8_t enc2_a;   // GPIO 27 (INPUT_PULLUP)
  uint8_t enc2_b;   // GPIO 32 (INPUT_PULLUP)
  uint8_t enc2_sw;  // GPIO 33 (INPUT_PULLUP, active-low)

  uint8_t tp_sda;               // GPIO 21 (ext. 4.7k pull-up R8)
  uint8_t tp_scl;               // GPIO 22 (ext. 4.7k pull-up R9)
  uint32_t tp_i2c_hz = 400000;  // drop to 100000 if noisy
};

enum class EncId : uint8_t {
  Enc1 = 0,
  Enc2 = 1
};

struct JoyState {
  uint16_t x_mv = 0;
  uint16_t y_mv = 0;
  float x = 0.0f;  // normalized -1.0 .. +1.0 (deadzone applied)
  float y = 0.0f;
};

struct TrackpadFinger {
  bool is_down = false;
  bool just_pressed = false;
  bool just_released = false;
  int x = 0;
  int y = 0;
  int dx = 0;
  int dy = 0;
};

struct TrackpadState {
  bool updated = false;
  uint8_t touch_count = 0;
  TrackpadFinger fingers[2] = {};
  bool tapped = false;
  bool two_finger_tapped = false;
  int scroll_dx = 0;
  int scroll_dy = 0;
  float pinch_dist = 0.0f;
};

class Input {
public:
  // Unified 8-bit button mask:
  //   bit  0    = SPDT (SW5)
  //   bits 1..4 = ladder tactiles in calibration order
  //   bits 5..7 = digital switches below
  static constexpr uint8_t BTN_SPDT = 1u << 0;
  static constexpr uint8_t LADDER_BITS = 0x1Fu;
  static constexpr uint8_t BTN_ENC1_SW = 1u << 5;
  static constexpr uint8_t BTN_ENC2_SW = 1u << 6;
  static constexpr uint8_t BTN_JOY_SW = 1u << 7;

private:
  static constexpr size_t DIGITAL_BTN_COUNT = 3;
  static constexpr size_t ENC_COUNT = 2;

  struct DigitalBtn {
    uint8_t pin = 0;
    uint8_t mask_bit = 0;
    bool active_high = false;
    bool raw_pressed = false;
    bool stable_pressed = false;
    uint32_t last_change_ms = 0;
  };

  struct Encoder {
    uint8_t pin_a = 0;
    uint8_t pin_b = 0;
    uint8_t last_ab = 0;
    int16_t delta = 0;
    int32_t total_steps = 0;
  };

  // --- Ladder ---
  uint8_t _pin_ladder_adc = 0;
  storage::CalData _cal = {};
  bool _has_cal = false;
  uint8_t _ladder_mask = 0;
  uint8_t _ladder_cand = 0;
  uint32_t _ladder_cand_ms = 0;
  bool _has_ladder_cand = false;
  uint16_t _ladder_mv = 0;
  uint16_t _ladder_err_mv = 0;
  bool _ladder_in_band = false;
  uint32_t _last_ladder_ms = 0;

  // --- Unified button state ---
  uint8_t _btn_mask = 0;
  uint8_t _pressed_mask = 0;
  uint8_t _released_mask = 0;

  // --- Digital switches & encoders ---
  DigitalBtn _digital[DIGITAL_BTN_COUNT] = {};
  Encoder _encoders[ENC_COUNT] = {};

  // --- Joystick ---
  uint8_t _pin_joy_x = 0;
  uint8_t _pin_joy_y = 0;
  uint16_t _joy_center_x = 1650;
  uint16_t _joy_center_y = 1650;
  uint32_t _last_joy_ms = 0;
  JoyState _joy = {};

  PS4Trackpad _trackpad;
  TrackpadState _tp = {};
  uint32_t _last_tp_ms = 0;

  void pollTrackpad(uint32_t now_ms);

  uint16_t readAvgMv(uint8_t pin, uint8_t samples) const;
  uint8_t findClosestLadder(uint16_t mv, uint16_t& out_err) const;
  float normalizeAxis(uint16_t mv, uint16_t center_mv) const;

  void pollEncoders();
  void pollDigitalButtons(uint32_t now_ms);
  void pollLadder(uint32_t now_ms);
  void pollJoystick(uint32_t now_ms);

public:
  void begin(const InputPins& pins);
  void setCalibration(const storage::CalData& cal);
  void clearCalibration();
  void calibrateJoystickCenter();

  void update(uint32_t now_ms, bool read_ladder = true);

  // --- Buttons ---
  bool hasCalibration() const {
    return _has_cal;
  }
  uint8_t getButtonMask() const {
    return _btn_mask;
  }
  uint8_t getLadderMask() const {
    return _ladder_mask;
  }
  uint8_t getPressedMask() const {
    return _pressed_mask;
  }
  uint8_t getReleasedMask() const {
    return _released_mask;
  }

  bool isDown(uint8_t bit) const {
    return (_btn_mask & bit) != 0;
  }
  bool justPressed(uint8_t bit) const {
    return (_pressed_mask & bit) != 0;
  }
  bool justReleased(uint8_t bit) const {
    return (_released_mask & bit) != 0;
  }

  // --- Ladder diagnostics ---
  uint16_t getLadderMv() const {
    return _ladder_mv;
  }
  uint16_t getLadderErrMv() const {
    return _ladder_err_mv;
  }
  bool isLadderInBand() const {
    return _ladder_in_band;
  }

  // --- Encoders ---
  int16_t getEncoderDelta(EncId id) const {
    return _encoders[static_cast<size_t>(id)].delta;
  }
  int32_t getEncoderTotal(EncId id) const {
    return _encoders[static_cast<size_t>(id)].total_steps;
  }
  void resetEncoder(EncId id) {
    auto& e = _encoders[static_cast<size_t>(id)];
    e.delta = 0;
    e.total_steps = 0;
  }

  // --- Joystick ---
  const JoyState& getJoystick() const {
    return _joy;
  }


  explicit Input(uint8_t tp_addr = 0x64)
    : _trackpad(tp_addr) {}

  // --- Trackpad ---
  const TrackpadState& getTrackpadState() const {
    return _tp;
  }
  PS4Trackpad& getTrackpad() {
    return _trackpad;
  }
  const PS4Trackpad& getTrackpad() const {
    return _trackpad;
  }
};