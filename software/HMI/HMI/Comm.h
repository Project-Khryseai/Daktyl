#pragma once
#include <stdint.h>
#include <stddef.h>
#include <Protocol.h>

class Comm {
private:
  uint8_t _peer_mac[6] = { 0 };
  uint16_t _seq = 0;
  uint32_t _tx_fail = 0;

  void fillHeader(protocol::Header& hdr, protocol::MsgType type);
  bool sendBytes(const void* data, size_t len);

public:
  bool begin(const uint8_t dongle_mac[6]);
  bool sendHeartbeat(uint8_t layout_id, uint8_t shift_depth);
  bool sendKeyboard(uint8_t mods, const uint8_t keys[6]);
  bool sendMouse(int16_t dx, int16_t dy, int8_t wheel, int8_t hwheel, uint8_t buttons);
  bool sendConsumer(uint16_t usage_code);
  bool sendCmd(protocol::DongleCmdPhys phys, uint8_t p1, uint8_t p2, uint32_t u32, float f32 = 0.0f);

  uint32_t getTxFailCount() const {
    return _tx_fail;
  }
  uint16_t getSeq() const {
    return _seq;
  }
};