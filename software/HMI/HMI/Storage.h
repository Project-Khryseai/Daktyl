#pragma once
#include <stdint.h>
#include <stddef.h>

namespace storage {

constexpr uint8_t SW_BIT_SPDT = (1u << 0);  // SW5 (220k)
constexpr uint8_t SW_BIT_SW4 = (1u << 1);   // SW4
constexpr uint8_t SW_BIT_SW3 = (1u << 2);   // SW3
constexpr uint8_t SW_BIT_SW2 = (1u << 3);   // SW2
constexpr uint8_t SW_BIT_SW1 = (1u << 4);   // SW1

constexpr size_t LADDER_INPUT_COUNT = 5;
constexpr size_t LADDER_STATE_COUNT = 1u << LADDER_INPUT_COUNT;  // 32

struct CalData {
  uint16_t noise_mv;
  uint16_t state_mv[LADDER_STATE_COUNT];
  uint16_t tolerance_mv[LADDER_STATE_COUNT];
};

bool loadCalibration(CalData& out);
bool saveCalibration(const CalData& data);
void clearCalibration();

}