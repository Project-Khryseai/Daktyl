#pragma once
#include <stdint.h>
#include <Protocol.h>

class Output {
private:
  uint8_t _last_buttons = 0;
  uint16_t _last_consumer = 0;
  uint32_t _last_log_ms = 0;

public:
  void begin();
  void applyKeyboard(const protocol::MsgHidKeyboard& msg);
  void applyMouse(const protocol::MsgHidMouse& msg);
  void applyConsumer(const protocol::MsgHidConsumer& msg);
  void executeCmd(const protocol::MsgDongleCmd& cmd);
  void releaseAll();
  void tick(uint32_t now_ms, bool connected, uint8_t layout_id, uint8_t shift_depth,
            uint32_t rx, uint32_t dropped);
};