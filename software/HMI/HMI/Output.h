#pragma once
#include <stdint.h>
#include <stddef.h>

struct RgbPins {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

struct Rgb {
  uint8_t r;
  uint8_t g;
  uint8_t b;
};

namespace colors {
constexpr Rgb Off = { 0, 0, 0 };
constexpr Rgb Red = { 255, 0, 0 };
constexpr Rgb Green = { 0, 255, 0 };
constexpr Rgb Blue = { 0, 0, 255 };
constexpr Rgb Yellow = { 255, 255, 0 };
constexpr Rgb Cyan = { 0, 255, 255 };
constexpr Rgb White = { 255, 255, 255 };
}

struct Note {
  uint16_t freq_hz;  // 0 = silence
  uint16_t duration_ms;
};

enum class LedId : uint8_t {
  Rgb1,
  Rgb2,
};


enum class Sound : uint8_t {
  Tick,
  Error,
  CalDone,
};

class Output {
private:
  RgbPins _rgb1 = { 0, 0, 0 };
  RgbPins _rgb2 = { 0, 0, 0 };
  uint8_t _pin_piezo = 0;
  bool _led_active_low = false;

  // Backs playTone() so _pattern never points at a destroyed local variable
  Note _single_note = { 0, 0 };
  const Note* _pattern = nullptr;
  size_t _pattern_len = 0;
  size_t _pattern_idx = 0;
  uint32_t _step_start_ms = 0;
  bool _playing = false;

  void startStep(size_t index, uint32_t now_ms);
  void writeRgb(const RgbPins& pins, Rgb color);

public:
  void begin(const RgbPins& rgb1, const RgbPins& rgb2,
             uint8_t pin_piezo);

  // Call every loop() iteration to advance piezo patterns
  void update(uint32_t now_ms);


  void setRgb(Rgb color, LedId id);

  // Piezo buzzer — non-blocking - new calls replace the active sound
  void playTone(uint16_t freq_hz, uint16_t duration_ms);
  void playPattern(const Note* notes, size_t count);
  void playSound(Sound sound);
  void stopSound();
  bool isPlaying() const {
    return _playing;
  }

  // LCD hook for future
  void showText(const char* line1, const char* line2 = nullptr);
};