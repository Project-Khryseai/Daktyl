#pragma once
#include <stdint.h>
#include <stddef.h>
#include <Protocol.h>

struct RxFrame {
  uint8_t src_mac[6];
  uint8_t len;
  uint8_t data[protocol::MAX_PACKET_SIZE];
};

class Comm {
private:
  uint8_t _peer_mac[6] = { 0 };
  bool _has_peer = false;
  bool _ap_on = false;
  uint16_t _tx_seq = 0;

public:
  bool begin();
  bool pop(RxFrame& out);
  bool popSnapshot(InputSnapshot& out, uint8_t* src_mac_out = nullptr);
  void updatePeer(const uint8_t mac[6]);
  bool hasPeer() const {
    return _has_peer;
  }
  void setConfigAp(bool enable, const char* ssid = "Daktyl-Config", const char* pass = "daktyl123");
  bool sendRaw(const void* data, size_t len);
  uint16_t nextSeq() {
    return _tx_seq++;
  }
};