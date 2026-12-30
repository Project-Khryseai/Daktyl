#pragma once
#include <stdint.h>
#include <stddef.h>

namespace protocol
{
  // Must match the channel configured on the HMI sender.
  constexpr uint8_t ESP_NOW_CHANNEL = 1;
  constexpr size_t MAX_PACKET_SIZE = 250; // ESP-NOW max payload size

  // StatusPacket flags (Dongle -> HMI)
  constexpr uint8_t STATUS_FLAG_RGB1 = 1u << 0; // update layout RGB1 LED
  constexpr uint8_t STATUS_FLAG_RGB2 = 1u << 1; // update user RGB2 LED
  constexpr uint8_t STATUS_FLAG_BEEP = 1u << 2; // play piezo tone

  constexpr uint8_t STATUS_FLAG_CALIBRATE = (1u << 3); // adjust bit if 0..2 are already used (RGB1, RGB2, BEEP)
} // namespace protocol

// Shared between the thin HMI (classic ESP32) and the ESP32-S3 dongle.
struct __attribute__((packed)) InputSnapshot
{
  uint32_t seq;        // offset 0  — monotonic counter (drop/reorder check)
  uint32_t buttons;    // offset 4  — bitmask, up to 32 digital inputs
  int16_t joyX, joyY;  // offset 8
  int16_t encCount[2]; // offset 12 — cumulative ticks (never reset)
  uint16_t tpX[2];     // offset 16 — finger 0, finger 1 X
  uint16_t tpY[2];     // offset 20 — finger 0, finger 1 Y
  uint8_t tpId[2];     // offset 24 — tracking ID per finger
  uint8_t tpFlags;     // offset 26 — bit0: f0 active, bit1: f1 active
};

// Reverse telemetry/feedback packet (Dongle -> HMI).
struct __attribute__((packed)) StatusPacket
{
  uint8_t flags;       // STATUS_FLAG_* bitmask
  uint8_t rgb1[3];     // layout indicator LED (R, G, B)
  uint8_t rgb2[3];     // user LED (R, G, B)
  uint16_t beepFreqHz; // piezo frequency in Hz (0 = silence)
  uint16_t beepMs;     // piezo duration in ms
  uint8_t layerMask;   // active layer bitmask (optional HMI display/debug)
};

static_assert(sizeof(InputSnapshot) == 27, "InputSnapshot must stay 27 bytes");
static_assert(sizeof(StatusPacket) == 12, "StatusPacket must stay 12 bytes");