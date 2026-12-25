#include <Arduino.h>
#include "Output.h"

constexpr uint16_t NOTE_REST = 0;
constexpr uint16_t NOTE_A3 = 220;
constexpr uint16_t NOTE_A4 = 440;
constexpr uint16_t NOTE_C5 = 523;
constexpr uint16_t NOTE_D5 = 587;
constexpr uint16_t NOTE_E5 = 659;
constexpr uint16_t NOTE_G5 = 784;
constexpr uint16_t NOTE_C6 = 1047;

static constexpr Note PAT_TICK[] = { { NOTE_C6, 25 } };
static constexpr Note PAT_ERROR[] = { { NOTE_A3, 120 }, { NOTE_REST, 60 }, { NOTE_A3, 180 } };
static constexpr Note PAT_CAL_DONE[] = { { NOTE_C5, 90 }, { NOTE_E5, 90 }, { NOTE_G5, 90 }, { NOTE_C6, 180 } };

static constexpr uint32_t RGB_PWM_FREQ = 5000;
static constexpr uint8_t RGB_PWM_BITS = 8;

static constexpr uint32_t PIEZO_INIT_FREQ = 2000;
static constexpr uint8_t PIEZO_PWM_BITS = 10;

void Output::startStep(size_t index, uint32_t now_ms) {
  _pattern_idx = index;
  _step_start_ms = now_ms;
  ledcWriteTone(_pin_piezo, _pattern[index].freq_hz);  // 0 = silence
}

void Output::writeRgb(const RgbPins& pins, Rgb color) {
  ledcWrite(pins.r, color.r);
  ledcWrite(pins.g, color.g);
  ledcWrite(pins.b, color.b);
}

void Output::begin(const RgbPins& rgb1, const RgbPins& rgb2,
                   uint8_t pin_piezo) {
  _pin_piezo = pin_piezo;
  ledcAttach(_pin_piezo, PIEZO_INIT_FREQ, PIEZO_PWM_BITS);
  ledcWriteTone(_pin_piezo, 0);

  _rgb1 = rgb1;
  ledcAttach(_rgb1.r, RGB_PWM_FREQ, RGB_PWM_BITS);
  ledcAttach(_rgb1.g, RGB_PWM_FREQ, RGB_PWM_BITS);
  ledcAttach(_rgb1.b, RGB_PWM_FREQ, RGB_PWM_BITS);

  _rgb2 = rgb2;
  ledcAttach(_rgb2.r, RGB_PWM_FREQ, RGB_PWM_BITS);
  ledcAttach(_rgb2.g, RGB_PWM_FREQ, RGB_PWM_BITS);
  ledcAttach(_rgb2.b, RGB_PWM_FREQ, RGB_PWM_BITS);

  setRgb({ 0, 0, 0 }, LedId::Rgb1);
  setRgb({ 0, 0, 0 }, LedId::Rgb2);
}

void Output::update(uint32_t now_ms) {
  if (!_playing) return;

  if ((now_ms - _step_start_ms) < _pattern[_pattern_idx].duration_ms) {
    return;  // still playing current note
  }

  const size_t next = _pattern_idx + 1;
  if (next < _pattern_len) {
    startStep(next, now_ms);
  } else {
    stopSound();
  }
}

void Output::setRgb(Rgb color, LedId id) {
  switch (id) {
    case LedId::Rgb1:
      writeRgb(_rgb1, color);
      break;
    case LedId::Rgb2:
      writeRgb(_rgb2, color);
      break;
  }
}

void Output::playTone(uint16_t freq_hz, uint16_t duration_ms) {
  _single_note = { freq_hz, duration_ms };
  playPattern(&_single_note, 1);
}

void Output::playPattern(const Note* notes, size_t count) {
  if (notes == nullptr || count == 0) {
    stopSound();
    return;
  }

  _pattern = notes;
  _pattern_len = count;
  _playing = true;
  startStep(0, millis());
}

void Output::playSound(Sound sound) {
  switch (sound) {
    case Sound::Tick:
      playPattern(PAT_TICK, sizeof(PAT_TICK) / sizeof(PAT_TICK[0]));
      break;
    case Sound::Error:
      playPattern(PAT_ERROR, sizeof(PAT_ERROR) / sizeof(PAT_ERROR[0]));
      break;
    case Sound::CalDone:
      playPattern(PAT_CAL_DONE, sizeof(PAT_CAL_DONE) / sizeof(PAT_CAL_DONE[0]));
      break;
  }
}

void Output::stopSound() {
  ledcWriteTone(_pin_piezo, 0);
  _playing = false;
  _pattern = nullptr;
  _pattern_len = 0;
  _pattern_idx = 0;
}
