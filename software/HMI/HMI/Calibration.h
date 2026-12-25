#pragma once
#include <stdint.h>
#include "Output.h"
#include "Storage.h"

enum class CalState : uint8_t {
  Idle = 0,
  SampleBaseline,
  WaitPress,
  WaitRelease,
  WaitRefChord,
  WaitMidChord,
  Done,
  Aborted,
};

class Calibration {
private:
  uint8_t _pin_adc = 0;
  Output* _output = nullptr;

  CalState _state = CalState::Idle;
  uint8_t _step = 0;        // 0..3: SW1..SW4, 4: SW5 (SPDT)
  uint32_t _state_ms = 0;   // state start timestamp (timeout)
  uint32_t _stable_ms = 0;  // when reading first stayed steady
  uint16_t _last_mv = 0;
  uint16_t _baseline_mv = 0;
  bool _has_stable = false;

  uint16_t _single_mv[storage::LADDER_INPUT_COUNT] = {};
  storage::CalData _work_data = {};

  uint8_t stepToInputIndex(uint8_t step) const;
  uint16_t sampleAvgMv(uint8_t samples, uint16_t* out_spread_mv = nullptr) const;
  bool isCollision(uint16_t new_mv, uint8_t up_to_step) const;
  bool buildStateTable(uint16_t vref_mv);
  uint8_t _mid_mask = 0;
  uint16_t _mid_mv = 0;
  uint8_t findMidRefMask() const;
  void applyMidBendCorrection(uint8_t mid_mask, uint16_t mid_mv, uint8_t high_mask);
  void enterState(CalState next, uint32_t now_ms);

  uint16_t _vref_mv = 3300;
  float predictChordMv(uint8_t mask, float vref_mv) const;
  uint16_t fitVrefMv(uint8_t chord_mask, uint16_t chord_mv) const;

public:
  void begin(uint8_t pin_ladder_adc, Output& output);
  void start(uint32_t now_ms);

  // Returns true on the single tick it finishes (Done or Aborted).
  bool update(uint32_t now_ms);

  bool isActive() const {
    return _state == CalState::SampleBaseline
           || _state == CalState::WaitPress
           || _state == CalState::WaitRelease
           || _state == CalState::WaitRefChord
           || _state == CalState::WaitMidChord;
  }

  bool succeeded() const {
    return _state == CalState::Done;
  }

  CalState getState() const {
    return _state;
  }

  uint8_t getStep() const {
    return _step;
  }

  const storage::CalData& getData() const {
    return _work_data;
  }

  uint16_t getVrefMv() const {
    return _vref_mv;
  }

  uint8_t getMidRefMask() const {
    return _mid_mask;
  }
};