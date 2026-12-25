#pragma once
#include <stdint.h>

// Hardware pin mapping
namespace pins {

// Built-in BOOT button
constexpr uint8_t CAL_TRIGGER = 0;


// ================ Complex input =================
// Joystick
static constexpr uint8_t PIN_JOY_SW = 36;      // VP  (input-only, ext. 10k pull-down R7)
static constexpr uint8_t PIN_JOY_X = 34;       // D34 (input-only, ADC1_CH6)
static constexpr uint8_t PIN_JOY_Y = 35;       // D35 (input-only, ADC1_CH7)

// Trackpad (I2C)
static constexpr uint8_t PIN_SDA = 21;  // D21 (R8 4.7k pull-up)
static constexpr uint8_t PIN_SCL = 22;  // D22 (R9 4.7k pull-up)

// SPDT + 4 tactile NEEDS calibration
static constexpr uint8_t PIN_LADDER_ADC = 39;  // VN  (input-only, ext. 22k pull-down R6)

// Encoder 1 RESERVED
static constexpr uint8_t PIN_ENC1_A = 25;   // D25 (SW6)
static constexpr uint8_t PIN_ENC1_B = 26;   // D26 (SW6)
static constexpr uint8_t PIN_ENC1_SW = 23;  // D23 (SW6 push)

// Encoder 2
static constexpr uint8_t PIN_ENC2_A = 27;   // D27 (SW7)
static constexpr uint8_t PIN_ENC2_B = 32;   // D32 (SW7)
static constexpr uint8_t PIN_ENC2_SW = 33;  // D33 (SW7 push)

// =============== OUTPUT ==============
// RGB 1 RESERVED
static constexpr uint8_t PIN_RGB1_R = 13;  // D13 (R10 220 ohm)
static constexpr uint8_t PIN_RGB1_G = 14;  // D14 (R11 470 ohm)
static constexpr uint8_t PIN_RGB1_B = 16;  // RX2 (R12 330 ohm)

// RGB 2
static constexpr uint8_t PIN_RGB2_R = 17;  // TX2 (R13 220 ohm)
static constexpr uint8_t PIN_RGB2_G = 18;  // D18 (R14 470 ohm)
static constexpr uint8_t PIN_RGB2_B = 19;  // D19 (R15 330 ohm)

// Buzzer
static constexpr uint8_t PIN_PIEZO = 4;  // D4  (R16 100 ohm -> BZ1)



}