// TODO(thesis): Add section on classic ESP32 ADC_11db nonlinearity & rail shift
//   1. Measure analogReadMilliVolts() vs DMM (2.0-2.8 V) on a 2nd ESP32 unit
//      to compare chip-to-chip curve variance against Daktyl prototype (#1).
//   2. Prototype #1 baseline (USB ~3330 mV, battery ~3100 mV, 22 kOhm pull-down):
//      - mask  8 (01000): raw pred 2307 mV | measured 2307-2309 mV
//      - mask 14 (01110): raw pred 2482 mV | measured 2492-2494 mV (+11 mV hump)
//      - mask 15 (01111): raw pred 2502 mV | measured 2515 mV      (+13 mV hump)
//      - mask 30 (11110): raw pred 2654 mV | measured 2653-2654 mV (anchored)
//   3. Cover WaitRefChord (fitVrefMv) + WaitMidChord (applyMidBendCorrection)
//      vs. hardware fixes (12 kOhm pull-down, digital SW5, live 3V3 divider).

#include "Storage.h"
#include "esp32-hal-adc.h"
#include "Calibration.h"
#include "Output.h"

static constexpr uint32_t PRESS_TIMEOUT_MS = 10000;  // 10 s to press a switch
static constexpr uint16_t PRESS_MIN_DELTA_MV = 100;  // SW5 alone is ~300 mV
static constexpr uint32_t PRESS_HOLD_MS = 400;       // how long it must stay steady
static constexpr uint32_t RELEASE_HOLD_MS = 200;
static constexpr uint16_t STABLE_BAND_MV = 15;  // allowed jitter around anchor
static constexpr uint8_t POLL_SAMPLES = 16;     // reads per loop() tick
static constexpr uint8_t CAPTURE_SAMPLES = 32;  // cleaner read when locking in
static constexpr uint32_t CHORD_HOLD_MS = 700;

void Calibration::begin(uint8_t pin_ladder_adc, Output& output) {
  _pin_adc = pin_ladder_adc;
  analogSetPinAttenuation(_pin_adc, ADC_11db);
  _output = &output;
}

void Calibration::start(uint32_t now_ms) {
  _work_data = {};

  for (size_t i = 0; i < storage::LADDER_INPUT_COUNT; ++i) {
    _single_mv[i] = 0;
  }

  _mid_mask = 0;
  _mid_mv = 0;
  _vref_mv = 3300;
  _step = 0;
  enterState(CalState::SampleBaseline, now_ms);
}

uint16_t Calibration::sampleAvgMv(uint8_t samples, uint16_t* out_spread_mv) const {
  if (samples == 0) {
    if (out_spread_mv != nullptr) {
      *out_spread_mv = 0;
    }
    return 0;
  }

  uint32_t sum = 0;
  uint16_t min_mv = 0xFFFF;
  uint16_t max_mv = 0;

  for (uint8_t i = 0; i < samples; ++i) {
    const uint16_t mv = static_cast<uint16_t>(analogReadMilliVolts(_pin_adc));
    sum += mv;
    if (mv < min_mv) min_mv = mv;
    if (mv > max_mv) max_mv = mv;
  }

  if (out_spread_mv != nullptr) {
    *out_spread_mv = max_mv - min_mv;
  }

  return static_cast<uint16_t>(sum / samples);
}

void Calibration::enterState(CalState next, uint32_t now_ms) {
  _state = next;
  _state_ms = now_ms;
  _has_stable = false;

  switch (_state) {
    case CalState::WaitPress:
      _output->setRgb(colors::Red, LedId::Rgb1);
      _output->playSound(Sound::Tick);
      break;
    case CalState::WaitRelease:
      _output->setRgb(colors::Green, LedId::Rgb1);
      _output->playSound(Sound::Tick);
      break;
    case CalState::Done:
      _output->setRgb(colors::Blue, LedId::Rgb1);
      _output->playSound(Sound::CalDone);
      break;
    case CalState::Aborted:
      _output->setRgb(colors::Red, LedId::Rgb1);
      _output->playSound(Sound::Error);
      break;
    case CalState::WaitRefChord:
      _output->setRgb(colors::Cyan, LedId::Rgb1);
      _output->playSound(Sound::Tick);
      break;
    case CalState::WaitMidChord:
      _output->setRgb(colors::Yellow, LedId::Rgb1);
      _output->playSound(Sound::Tick);
      break;
    default:
      break;
  }
}

bool Calibration::update(uint32_t now_ms) {
  if (!isActive()) return false;

  switch (_state) {
    case CalState::SampleBaseline:
      _baseline_mv = sampleAvgMv(POLL_SAMPLES * 4, &_work_data.noise_mv);
      enterState(CalState::WaitPress, now_ms);
      break;

    case CalState::WaitPress:
      {
        if (now_ms - _state_ms >= PRESS_TIMEOUT_MS) {
          enterState(CalState::Aborted, now_ms);
          return true;
        }

        const uint16_t mv = sampleAvgMv(POLL_SAMPLES);
        if (mv < (_baseline_mv + PRESS_MIN_DELTA_MV)) {
          _has_stable = false;
          break;
        }

        if (!_has_stable) {
          _last_mv = mv;
          _stable_ms = now_ms;
          _has_stable = true;
          break;
        }

        const uint16_t diff = (mv > _last_mv) ? (mv - _last_mv) : (_last_mv - mv);
        if (diff > STABLE_BAND_MV) {
          _last_mv = mv;
          _stable_ms = now_ms;
          break;
        }

        if ((now_ms - _stable_ms) >= PRESS_HOLD_MS) {
          const uint16_t captured = sampleAvgMv(CAPTURE_SAMPLES);
          if (isCollision(captured, _step)) {
            _output->playSound(Sound::Error);
            _has_stable = false;
            break;
          }
          _single_mv[stepToInputIndex(_step)] = captured;
          enterState(CalState::WaitRelease, now_ms);
        }
        break;
      }

    case CalState::WaitRelease:
      {
        if ((now_ms - _state_ms) >= PRESS_TIMEOUT_MS) {
          enterState(CalState::Aborted, now_ms);
          return true;
        }

        const uint16_t mv = sampleAvgMv(POLL_SAMPLES);
        if (mv >= (_baseline_mv + PRESS_MIN_DELTA_MV)) {
          _has_stable = false;
          break;
        }

        if (!_has_stable) {
          _stable_ms = now_ms;
          _has_stable = true;
          break;
        }

        if ((now_ms - _stable_ms) < RELEASE_HOLD_MS) {
          break;
        }

        _step += 1;
        if (_step < storage::LADDER_INPUT_COUNT) {
          enterState(CalState::WaitPress, now_ms);
        } else {
          enterState(CalState::WaitRefChord, now_ms);
        }
        break;
      }

    case CalState::WaitRefChord:
      {
        if ((now_ms - _state_ms) >= PRESS_TIMEOUT_MS) {
          enterState(CalState::Aborted, now_ms);
          return true;
        }

        // All 4 tactiles held together (bits 4..1), SW5 OFF (bit 0)
        static constexpr uint8_t REF_CHORD_MASK = 0x1E;
        const uint16_t min_chord_mv = static_cast<uint16_t>(predictChordMv(REF_CHORD_MASK, 2950.0f));
        const uint16_t mv = sampleAvgMv(POLL_SAMPLES);

        if (mv < min_chord_mv) {
          _has_stable = false;
          break;
        }

        if (!_has_stable) {
          _last_mv = mv;
          _stable_ms = now_ms;
          _has_stable = true;
          break;
        }

        const uint16_t diff = (mv > _last_mv) ? (mv - _last_mv) : (_last_mv - mv);
        if (diff > STABLE_BAND_MV) {
          _last_mv = mv;
          _stable_ms = now_ms;
          break;
        }

        if ((now_ms - _stable_ms) >= CHORD_HOLD_MS) {
          const uint16_t captured = sampleAvgMv(CAPTURE_SAMPLES);
          const uint16_t fitted = fitVrefMv(REF_CHORD_MASK, captured);

          if (fitted < 2850 || fitted > 3600) {
            _output->playSound(Sound::Error);
            _has_stable = false;
            break;
          }

          _vref_mv = fitted;
          _mid_mask = findMidRefMask();
          enterState(CalState::WaitMidChord, now_ms);
        }
        break;
      }
    case CalState::WaitMidChord:
      {
        if ((now_ms - _state_ms) >= PRESS_TIMEOUT_MS) {
          enterState(CalState::Aborted, now_ms);
          return true;
        }

        const uint16_t est_mid = static_cast<uint16_t>(predictChordMv(_mid_mask, _vref_mv));
        const uint16_t mv = sampleAvgMv(POLL_SAMPLES);
        if (mv < (est_mid - 25) || mv > (est_mid + 18)) {
          _has_stable = false;
          break;
        }

        if (!_has_stable) {
          _last_mv = mv;
          _stable_ms = now_ms;
          _has_stable = true;
          break;
        }

        const uint16_t diff = (mv > _last_mv) ? (mv - _last_mv) : (_last_mv - mv);
        if (diff > STABLE_BAND_MV) {
          _last_mv = mv;
          _stable_ms = now_ms;
          break;
        }

        if ((now_ms - _stable_ms) >= CHORD_HOLD_MS) {
          _mid_mv = sampleAvgMv(CAPTURE_SAMPLES);
          if (buildStateTable(_vref_mv) && storage::saveCalibration(_work_data)) {
            enterState(CalState::Done, now_ms);
          } else {
            enterState(CalState::Aborted, now_ms);
          }
          return true;
        }
        break;
      }
  }
  return false;
}

bool Calibration::buildStateTable(uint16_t vref_mv) {
  float a[storage::LADDER_INPUT_COUNT];
  for (size_t i = 0; i < storage::LADDER_INPUT_COUNT; ++i) {
    if (_single_mv[i] <= _baseline_mv || _single_mv[i] >= vref_mv) {
      return false;
    }
    a[i] = static_cast<float>(_single_mv[i]) / static_cast<float>(vref_mv - _single_mv[i]);
  }

  // 1. Fill state_mv indexed by logical mask
  _work_data.state_mv[0] = _baseline_mv;
  for (size_t mask = 1; mask < storage::LADDER_STATE_COUNT; ++mask) {
    float sum_a = 0.0f;
    for (size_t i = 0; i < storage::LADDER_INPUT_COUNT; ++i) {
      if (mask & (1u << i)) {
        sum_a += a[i];
      }
    }
    _work_data.state_mv[mask] = static_cast<uint16_t>(
      vref_mv * (sum_a / (1.0f + sum_a)) + 0.5f);
  }

  if (_mid_mv > 0 && _mid_mask != 0) {
    applyMidBendCorrection(_mid_mask, _mid_mv, 0x1E);
  }

  // 2. Sort a temporary index list by voltage ascending (insertion sort)
  uint8_t order[storage::LADDER_STATE_COUNT];
  for (size_t i = 0; i < storage::LADDER_STATE_COUNT; ++i) {
    order[i] = static_cast<uint8_t>(i);
  }
  for (size_t i = 1; i < storage::LADDER_STATE_COUNT; ++i) {
    const uint8_t key = order[i];
    const uint16_t key_mv = _work_data.state_mv[key];
    size_t j = i;
    while (j > 0 && _work_data.state_mv[order[j - 1]] > key_mv) {
      order[j] = order[j - 1];
      --j;
    }
    order[j] = key;
  }

  // 3. Reject collisions in voltage order
  for (size_t k = 1; k < storage::LADDER_STATE_COUNT; ++k) {
    if (_work_data.state_mv[order[k]] <= _work_data.state_mv[order[k - 1]]) {
      return false;
    }
  }

  // 4. Compute tolerances from true voltage neighbors, store at logical index
  for (size_t k = 0; k < storage::LADDER_STATE_COUNT; ++k) {
    const uint8_t idx = order[k];
    const uint16_t cur = _work_data.state_mv[idx];
    uint16_t min_gap = 0;

    if (k == 0) {
      min_gap = _work_data.state_mv[order[1]] - cur;
    } else if (k == storage::LADDER_STATE_COUNT - 1) {
      min_gap = cur - _work_data.state_mv[order[k - 1]];
    } else {
      const uint16_t gap_low = cur - _work_data.state_mv[order[k - 1]];
      const uint16_t gap_high = _work_data.state_mv[order[k + 1]] - cur;
      min_gap = (gap_low < gap_high) ? gap_low : gap_high;
    }

    _work_data.tolerance_mv[idx] = static_cast<uint16_t>((min_gap * 50u) / 100u);
  }

  return true;
}

uint8_t Calibration::stepToInputIndex(uint8_t step) const {
  return static_cast<uint8_t>((storage::LADDER_INPUT_COUNT - 1) - step);
}

bool Calibration::isCollision(uint16_t new_mv, uint8_t up_to_step) const {
  static constexpr uint16_t MIN_SINGLE_GAP_MV = 40;
  for (uint8_t s = 0; s < up_to_step; ++s) {
    const uint16_t prev = _single_mv[stepToInputIndex(s)];
    const uint16_t diff = (new_mv > prev) ? (new_mv - prev) : (prev - new_mv);
    if (diff < MIN_SINGLE_GAP_MV) {
      return true;
    }
  }
  return false;
}

float Calibration::predictChordMv(uint8_t mask, float vref_mv) const {
  float sum_a = 0.0f;
  for (size_t i = 0; i < storage::LADDER_INPUT_COUNT; ++i) {
    const float v = static_cast<float>(_single_mv[i]);
    if ((mask & (1u << i)) && v < vref_mv) {
      sum_a += v / (vref_mv - v);
    }
  }
  return vref_mv * (sum_a / (1.0f + sum_a));
}

uint16_t Calibration::fitVrefMv(uint8_t chord_mask, uint16_t chord_mv) const {
  float lo = 2750.0f;
  for (size_t i = 0; i < storage::LADDER_INPUT_COUNT; ++i) {
    if (chord_mask & (1u << i)) {
      const float min_v = static_cast<float>(_single_mv[i]) + 50.0f;
      if (min_v > lo) lo = min_v;
    }
  }
  float hi = 3650.0f;
  if (lo >= hi) return 0;

  for (int iter = 0; iter < 18; ++iter) {
    const float mid = 0.5f * (lo + hi);
    if (predictChordMv(chord_mask, mid) < static_cast<float>(chord_mv)) {
      lo = mid;
    } else {
      hi = mid;
    }
  }
  return static_cast<uint16_t>(0.5f * (lo + hi) + 0.5f);
}

uint8_t Calibration::findMidRefMask() const {
  uint8_t  best_idx = 0, second_idx = 0;
  uint16_t best_mv  = 0, second_mv  = 0;
  for (uint8_t s = 0; s < storage::LADDER_INPUT_COUNT - 1; ++s) {
    const uint8_t  idx = stepToInputIndex(s);
    const uint16_t mv  = _single_mv[idx];
    if (mv > best_mv) {
      second_mv  = best_mv;
      second_idx = best_idx;
      best_mv    = mv;
      best_idx   = idx;
    } else if (mv > second_mv) {
      second_mv  = mv;
      second_idx = idx;
    }
  }
  return static_cast<uint8_t>(0x1E & ~(1u << second_idx));
}

void Calibration::applyMidBendCorrection(uint8_t mid_mask, uint16_t mid_mv, uint8_t high_mask) {
  uint16_t p_low = 0;
  for (size_t i = 0; i < storage::LADDER_INPUT_COUNT; ++i) {
    if (_single_mv[i] > p_low) p_low = _single_mv[i];
  }
  const uint16_t p_mid  = _work_data.state_mv[mid_mask];
  const uint16_t p_high = _work_data.state_mv[high_mask];
  if (!(p_low < p_mid && p_mid < p_high)) return;

  const float err_mid = static_cast<float>(mid_mv) - static_cast<float>(p_mid);
  if (err_mid <= -30.0f || err_mid >= 30.0f) return;

  for (size_t m = 0; m < storage::LADDER_STATE_COUNT; ++m) {
    const float p = static_cast<float>(_work_data.state_mv[m]);
    float shift = 0.0f;
    if (p > p_low && p <= p_mid) {
      shift = err_mid * (p - p_low) / (p_mid - p_low);
    } else if (p > p_mid && p < p_high) {
      shift = err_mid * (p_high - p) / (p_high - p_mid);
    }
    _work_data.state_mv[m] = static_cast<uint16_t>(p + shift + 0.5f);
  }
}