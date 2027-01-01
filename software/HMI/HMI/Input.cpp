#include "Input.h"
#include <Arduino.h>

static constexpr int8_t QEM[16] = {
  0, 1, -1, 0,
  -1, 0, 0, 1,
  1, 0, 0, -1,
  0, -1, 1, 0
};

static constexpr uint8_t LADDER_SAMPLES = 16;
static constexpr uint8_t JOY_SAMPLES = 8;
static constexpr uint8_t JOY_CENTER_SAMPLES = 32;
static constexpr uint32_t LADDER_POLL_MS = 5;
static constexpr uint32_t JOY_POLL_MS = 20;
static constexpr uint32_t BTN_DEBOUNCE_MS = 20;
static constexpr uint32_t LADDER_DEBOUNCE_MS = 20;
static constexpr uint16_t LADDER_OVER_MARGIN_MV = 150;
static constexpr int32_t JOY_DEADZONE_MV = 80;
static constexpr int32_t JOY_HALF_SPAN_MV = 1400;
static constexpr uint32_t TP_POLL_MS = 8;  // ~125 Hz

void Input::begin(const InputPins& pins) {
  _btn_mask = 0;

  // Save ADC pins
  _pin_ladder_adc = pins.ladder_adc;
  _pin_joy_x = pins.joy_x;
  _pin_joy_y = pins.joy_y;

  analogSetPinAttenuation(_pin_ladder_adc, ADC_11db);
  analogSetPinAttenuation(_pin_joy_x, ADC_11db);
  analogSetPinAttenuation(_pin_joy_y, ADC_11db);

  // Save digital switches
  _digital[0].pin = pins.enc1_sw;
  _digital[0].mask_bit = BTN_ENC1_SW;
  _digital[0].active_high = false;

  _digital[1].pin = pins.enc2_sw;
  _digital[1].mask_bit = BTN_ENC2_SW;
  _digital[1].active_high = false;

  _digital[2].pin = pins.joy_sw;
  _digital[2].mask_bit = BTN_JOY_SW;
  _digital[2].active_high = true;

  for (size_t i = 0; i < DIGITAL_BTN_COUNT; ++i) {
    DigitalBtn& b = _digital[i];
    pinMode(b.pin, b.active_high ? INPUT : INPUT_PULLUP);
    const bool pressed = (digitalRead(b.pin) == (b.active_high ? HIGH : LOW));
    b.raw_pressed = pressed;
    b.stable_pressed = pressed;
    b.last_change_ms = 0;
    if (pressed) {
      _btn_mask |= b.mask_bit;
    }
  }

  // Save encoders
  _encoders[0].pin_a = pins.enc1_a;
  _encoders[0].pin_b = pins.enc1_b;
  _encoders[1].pin_a = pins.enc2_a;
  _encoders[1].pin_b = pins.enc2_b;

  for (size_t i = 0; i < ENC_COUNT; ++i) {
    Encoder& e = _encoders[i];
    pinMode(e.pin_a, INPUT_PULLUP);
    pinMode(e.pin_b, INPUT_PULLUP);
    e.last_ab = static_cast<uint8_t>((digitalRead(e.pin_a) << 1) | digitalRead(e.pin_b));
    e.delta = 0;
    e.total_steps = 0;
  }

  calibrateJoystickCenter();

  _trackpad.begin(pins.tp_sda, pins.tp_scl, pins.tp_i2c_hz);
  Wire.setTimeOut(25);  // prevents a missing/glitched I2C device from stalling loop()
  _last_tp_ms = 0;
  _tp = {};
}

void Input::clearCalibration() {
  _cal = {};
  _has_cal = false;
  _ladder_mask = 0;
  _ladder_cand = 0;
  _ladder_cand_ms = 0;
  _has_ladder_cand = false;
  _ladder_mv = 0;
  _ladder_err_mv = 0;
  _ladder_in_band = false;
  _last_ladder_ms = 0;

  _btn_mask &= static_cast<uint8_t>(~LADDER_BITS);
  _pressed_mask = 0;
  _released_mask = 0;

}

void Input::setCalibration(const storage::CalData& cal) {
  clearCalibration();
  _cal = cal;
  _has_cal = true;
}

void Input::calibrateJoystickCenter() {
  _joy_center_x = readAvgMv(_pin_joy_x, JOY_CENTER_SAMPLES);
  _joy_center_y = readAvgMv(_pin_joy_y, JOY_CENTER_SAMPLES);

  _joy.x_mv = _joy_center_x;
  _joy.x = 0.0f;

  _joy.y_mv = _joy_center_y;
  _joy.y = 0.0f;
}

void Input::update(uint32_t now_ms, bool read_ladder) {
  _pressed_mask = 0;
  _released_mask = 0;
  for (auto& encoder : _encoders) encoder.delta = 0;

  _tp.updated = false;
  _tp.tapped = false;
  _tp.two_finger_tapped = false;
  _tp.scroll_dx = 0;
  _tp.scroll_dy = 0;
  for (auto& f : _tp.fingers) {
    f.just_pressed = false;
    f.just_released = false;
    f.dx = 0;
    f.dy = 0;
  }

  const uint8_t prev_mask = _btn_mask;

  pollEncoders();
  pollDigitalButtons(now_ms);
  if (read_ladder && _has_cal) pollLadder(now_ms);
  pollJoystick(now_ms);
  pollTrackpad(now_ms);


  _pressed_mask = static_cast<uint8_t>(_btn_mask & ~prev_mask);
  _released_mask = static_cast<uint8_t>(prev_mask & ~_btn_mask);

  
}


uint16_t Input::readAvgMv(uint8_t pin, uint8_t samples) const {
  if (samples == 0) return 0;

  uint32_t sum = 0;
  for (uint8_t i = 0; i < samples; ++i) {
    sum += analogReadMilliVolts(pin);
  }
  return static_cast<uint16_t>(sum / samples);
}

uint8_t Input::findClosestLadder(uint16_t mv, uint16_t& out_err) const {
  uint8_t best_mask = 0;
  out_err = 0xFFFF;

  for (size_t m = 0; m < storage::LADDER_STATE_COUNT; ++m) {
    const uint16_t target = _cal.state_mv[m];
    const uint16_t err = (mv > target) ? (mv - target) : (target - mv);
    if (err < out_err) {
      out_err = err;
      best_mask = static_cast<uint8_t>(m);
    }
  }
  return best_mask;
}


float Input::normalizeAxis(uint16_t mv, uint16_t center_mv) const {
  const int32_t diff = static_cast<int32_t>(mv) - static_cast<int32_t>(center_mv);
  const int32_t mag = (diff < 0) ? -diff : diff;
  if (mag <= JOY_DEADZONE_MV) return 0.0f;

  float out = static_cast<float>(mag - JOY_DEADZONE_MV)
              / static_cast<float>(JOY_HALF_SPAN_MV - JOY_DEADZONE_MV);
  if (out > 1.0f) out = 1.0f;
  return (diff > 0) ? out : -out;
}

void Input::pollEncoders() {
  for (size_t i = 0; i < ENC_COUNT; ++i) {
    Encoder& e = _encoders[i];
    const uint8_t ab = static_cast<uint8_t>((digitalRead(e.pin_a) << 1) | digitalRead(e.pin_b));
    if (ab != e.last_ab) {
      const int8_t dir = QEM[(e.last_ab << 2) | ab];
      e.delta += dir;
      e.total_steps += dir;
      e.last_ab = ab;
    }
  }
}

void Input::pollDigitalButtons(uint32_t now_ms) {
  for (size_t i = 0; i < DIGITAL_BTN_COUNT; ++i) {
    DigitalBtn& b = _digital[i];
    const bool raw = (digitalRead(b.pin) == (b.active_high ? HIGH : LOW));

    if (raw != b.raw_pressed) {
      b.raw_pressed = raw;
      b.last_change_ms = now_ms;
    } else if (raw != b.stable_pressed && (now_ms - b.last_change_ms) >= BTN_DEBOUNCE_MS) {
      b.stable_pressed = raw;
      if (b.stable_pressed) {
        _btn_mask |= b.mask_bit;
      } else {
        _btn_mask &= static_cast<uint8_t>(~b.mask_bit);
      }
    }
  }
}

void Input::pollLadder(uint32_t now_ms) {
  if ((now_ms - _last_ladder_ms) < LADDER_POLL_MS) return;
  _last_ladder_ms = now_ms;

  _ladder_mv = readAvgMv(_pin_ladder_adc, LADDER_SAMPLES);

  const uint16_t max_valid_mv =
    static_cast<uint16_t>(_cal.state_mv[storage::LADDER_STATE_COUNT - 1] + LADDER_OVER_MARGIN_MV);
  if (_ladder_mv > max_valid_mv) {
    _ladder_in_band = false;
    _has_ladder_cand = false;
    return;
  }

  const uint8_t cand = findClosestLadder(_ladder_mv, _ladder_err_mv);
  _ladder_in_band = (_ladder_err_mv <= _cal.tolerance_mv[cand]);

  if (cand == _ladder_mask) {
    _has_ladder_cand = false;
    return;
  }

  if (!_has_ladder_cand || cand != _ladder_cand) {
    _ladder_cand = cand;
    _ladder_cand_ms = now_ms;
    _has_ladder_cand = true;
    return;
  }

  if ((now_ms - _ladder_cand_ms) >= LADDER_DEBOUNCE_MS) {
    _ladder_mask = cand;
    _has_ladder_cand = false;
    _btn_mask = static_cast<uint8_t>((_btn_mask & ~LADDER_BITS) | (_ladder_mask & LADDER_BITS));
  }
}

void Input::pollJoystick(uint32_t now_ms) {
  if ((now_ms - _last_joy_ms) < JOY_POLL_MS) return;
  _last_joy_ms = now_ms;

  _joy.x_mv = readAvgMv(_pin_joy_x, JOY_SAMPLES);
  _joy.y_mv = readAvgMv(_pin_joy_y, JOY_SAMPLES);
  _joy.x = -1*normalizeAxis(_joy.x_mv, _joy_center_x);
  _joy.y = -1*normalizeAxis(_joy.y_mv, _joy_center_y);
}

void Input::pollTrackpad(uint32_t now_ms) {
  if ((now_ms - _last_tp_ms) < TP_POLL_MS) return;
  _last_tp_ms = now_ms;

  if (!_trackpad.read()) return;

  _tp.updated = true;
  _tp.touch_count = _trackpad.getTouchCount();
  _tp.tapped = _trackpad.justTapped();
  _tp.two_finger_tapped = _trackpad.justTwoFingerTapped();
  _tp.scroll_dx = _trackpad.getScrollDeltaX();
  _tp.scroll_dy = _trackpad.getScrollDeltaY();
  _tp.pinch_dist = _trackpad.getPinchDistance();

  for (uint8_t i = 0; i < 2; ++i) {
    TrackpadFinger& f = _tp.fingers[i];
    f.is_down = _trackpad.isTouched(i);
    f.just_pressed = _trackpad.justPressed(i);
    f.just_released = _trackpad.justReleased(i);
    f.x = _trackpad.getX(i);
    f.y = _trackpad.getY(i);
    f.dx = _trackpad.getDeltaX(i);
    f.dy = _trackpad.getDeltaY(i);
  }
}