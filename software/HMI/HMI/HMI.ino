#include <Arduino.h>
#include "Output.h"
#include "Storage.h"
#include "Calibration.h"
#include "Pins.h"

static constexpr uint8_t PIN_LADDER_ADC = 39;  // or pins::PIN_LADDER_ADC
static constexpr uint8_t MONITOR_SAMPLES = 16;
static constexpr uint32_t MONITOR_INTERVAL_MS = 250;

static Output output;
static Calibration cal;
static storage::CalData active_cal = {};
static bool has_cal = false;
static bool monitor_on = false;
static uint32_t last_mon_ms = 0;
static CalState last_state = CalState::Idle;
static uint8_t last_step = 0;

static const char* stateName(CalState s) {
  switch (s) {
    case CalState::Idle: return "Idle";
    case CalState::SampleBaseline: return "SampleBaseline";
    case CalState::WaitPress: return "WaitPress";
    case CalState::WaitRelease: return "WaitRelease";
    case CalState::Done: return "Done";
    case CalState::Aborted: return "Aborted";
    case CalState::WaitRefChord: return "WaitRefChord";
    case CalState::WaitMidChord: return "WaitMidChord";
  }
  return "?";
}

// bit4 (step 0) .. bit0 (step 4 / SW5)
static void formatMaskBits(uint8_t mask, char buf[6]) {
  for (int i = 0; i < 5; ++i) {
    buf[i] = (mask & (1u << (4 - i))) ? '1' : '0';
  }
  buf[5] = '\0';
}

static uint16_t readAvgMv(uint8_t samples) {
  uint32_t sum = 0;
  for (uint8_t i = 0; i < samples; ++i) {
    sum += static_cast<uint16_t>(analogReadMilliVolts(PIN_LADDER_ADC));
  }
  return static_cast<uint16_t>(sum / samples);
}

static void printSortedTable(const storage::CalData& d) {
  uint8_t order[storage::LADDER_STATE_COUNT];
  for (size_t i = 0; i < storage::LADDER_STATE_COUNT; ++i) {
    order[i] = static_cast<uint8_t>(i);
  }
  for (size_t i = 1; i < storage::LADDER_STATE_COUNT; ++i) {
    const uint8_t key = order[i];
    const uint16_t key_mv = d.state_mv[key];
    size_t j = i;
    while (j > 0 && d.state_mv[order[j - 1]] > key_mv) {
      order[j] = order[j - 1];
      --j;
    }
    order[j] = key;
  }

  Serial.printf("\n[Cal Table] noise_mv=%u\n", d.noise_mv);
  Serial.println("  rank | mask | bits(1..5) | state_mv | gap_mv | +/-tol");

  uint16_t min_gap = 0xFFFF;
  char bits[6];
  for (size_t k = 0; k < storage::LADDER_STATE_COUNT; ++k) {
    const uint8_t idx = order[k];
    const uint16_t mv = d.state_mv[idx];
    formatMaskBits(idx, bits);

    if (k == 0) {
      Serial.printf("   %2u  |  %2u  |   %s    |  %4u mV |   ---  | +/-%2u\n",
                    static_cast<unsigned>(k), idx, bits, mv, d.tolerance_mv[idx]);
    } else {
      const uint16_t gap = mv - d.state_mv[order[k - 1]];
      if (gap < min_gap) min_gap = gap;
      Serial.printf("   %2u  |  %2u  |   %s    |  %4u mV |  +%3u  | +/-%2u\n",
                    static_cast<unsigned>(k), idx, bits, mv, gap, d.tolerance_mv[idx]);
    }
  }
  Serial.printf("  tightest gap = %u mV\n\n", min_gap);
}

static void findClosest(const storage::CalData& d, uint16_t mv,
                        uint8_t& out_mask, uint16_t& out_err, bool& out_in_band) {
  out_mask = 0;
  out_err = 0xFFFF;
  for (size_t m = 0; m < storage::LADDER_STATE_COUNT; ++m) {
    const uint16_t target = d.state_mv[m];
    const uint16_t err = (mv > target) ? (mv - target) : (target - mv);
    if (err < out_err) {
      out_err = err;
      out_mask = static_cast<uint8_t>(m);
    }
  }
  out_in_band = (out_err <= d.tolerance_mv[out_mask]);
}

static void reloadFromNvs() {
  has_cal = storage::loadCalibration(active_cal);
  Serial.printf("[Test] loadCalibration -> %s\n",
                has_cal ? "TRUE" : "FALSE (no valid calibration in NVS)");
  if (has_cal) {
    printSortedTable(active_cal);
  }
}

void setup() {
  Serial.begin(115200);
  delay(150);

  output.begin({ pins::PIN_RGB1_R, pins::PIN_RGB1_G, pins::PIN_RGB1_B },
               { pins::PIN_RGB2_R, pins::PIN_RGB2_G, pins::PIN_RGB2_B },
               pins::PIN_PIEZO);
  cal.begin(PIN_LADDER_ADC, output);

  Serial.println("\n[Calibration Test]");
  reloadFromNvs();
  Serial.println("Commands: s=start cal  p=print table  m=toggle live monitor  c=clear NVS  r=restart");
}

void loop() {
  const uint32_t now_ms = millis();

  // Keep piezo/LED timing non-blocking (pass now_ms if your Output::update takes it)
  output.update(now_ms);

  if (cal.isActive()) {
    const bool finished = cal.update(now_ms);
    const CalState st = cal.getState();
    const uint8_t step = cal.getStep();

    if (st != last_state || step != last_step) {
      Serial.printf("[Cal] step %u -> %s\n", step, stateName(st));
      last_state = st;
      last_step = step;
    }

    if (finished) {
      if (cal.succeeded()) {
        Serial.printf("[Cal] DONE — vref_mv=%u, saved to NVS\n", cal.getVrefMv());
        reloadFromNvs();
      } else {
        Serial.printf("[Cal] ABORTED at step %u (NVS untouched)\n", step);
      }
    }
  }

  if (monitor_on && !cal.isActive() && (now_ms - last_mon_ms) >= MONITOR_INTERVAL_MS) {
    last_mon_ms = now_ms;
    const uint16_t mv = readAvgMv(MONITOR_SAMPLES);
    if (!has_cal) {
      Serial.printf("[Mon] %4u mV (no cal loaded)\n", mv);
    } else {
      uint8_t mask = 0;
      uint16_t err = 0;
      bool in_band = false;
      findClosest(active_cal, mv, mask, err, in_band);
      char bits[6];
      formatMaskBits(mask, bits);
      Serial.printf("[Mon] %4u mV -> mask %2u (%s) | pred=%4u err=%3u tol=+/-%2u %s\n",
                    mv, mask, bits, active_cal.state_mv[mask], err,
                    active_cal.tolerance_mv[mask], in_band ? "IN" : "DEAD");
    }
  }

  if (!Serial.available()) return;
  const char cmd = static_cast<char>(Serial.read());
  if (cmd == '\r' || cmd == '\n' || cmd == ' ') return;

  if (cmd == 'r') {
    Serial.println("[Test] Restarting...");
    Serial.flush();
    ESP.restart();
  }
  if (cal.isActive()) return;

  switch (cmd) {
    case 's':
      monitor_on = false;
      last_state = CalState::Idle;
      last_step = 255;
      Serial.println("[Cal] Starting — hands off, SW5 OFF (NC)");
      cal.start(now_ms);
      break;

    case 'p':
      reloadFromNvs();
      break;

    case 'm':
      monitor_on = !monitor_on;
      Serial.printf("[Mon] %s\n", monitor_on ? "ON" : "OFF");
      break;

    case 'c':
      storage::clearCalibration();
      has_cal = false;
      Serial.println("[Test] NVS cleared");
      break;

    default:
      Serial.printf("[Test] Unknown '%c' (s / p / m / c / r)\n", cmd);
      break;
  }
}