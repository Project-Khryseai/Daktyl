#pragma once
#include <stdint.h>
#include <stddef.h>
#include <Protocol.h>

struct RxFrame {
  uint8_t len;
  uint8_t data[protocol::MAX_PACKET_SIZE];
};

class Comm {
public:
  bool begin();
  bool pop(RxFrame& out);
};