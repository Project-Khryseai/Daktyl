#pragma once
#include <stdint.h>
#include <stddef.h>
#include <Protocol.h>

class Comm {
private:
  uint8_t _peer_mac[6] = { 0 };
  uint32_t _seq = 0;
  uint32_t _tx_ok = 0;
  uint32_t _tx_fail = 0;
  uint32_t _rx_status = 0;
  bool _ready = false;

public:
  // Pass dongle STA MAC for unicast, or {0xFF,...} for broadcast.
  bool begin(const uint8_t dongle_mac[6]);

  // Stamps snap.seq monotonically and transmits the 27-byte InputSnapshot over ESP-NOW.
  bool sendSnapshot(InputSnapshot& snap);

  // Drains incoming StatusPacket commands from the dongle (non-blocking).
  bool popStatus(StatusPacket& out);

  bool isReady() const {
    return _ready;
  }
  uint32_t getSeq() const {
    return _seq;
  }
  uint32_t getTxOkCount() const {
    return _tx_ok;
  }
  uint32_t getTxFailCount() const {
    return _tx_fail;
  }
  uint32_t getRxStatusCount() const {
    return _rx_status;
  }
};