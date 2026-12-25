#include <Arduino.h>
#include <USB.h>
#include <USBHIDKeyboard.h>
#include <USBHIDMouse.h>
#include <USBHIDConsumerControl.h>
#include <string.h>
#include "Output.h"

static USBHIDKeyboard s_kbd;
static USBHIDMouse s_mouse;
static USBHIDConsumerControl s_consumer;

void Output::begin() {
  s_kbd.begin();
  s_mouse.begin();
  s_consumer.begin();
  USB.begin();
}

void Output::applyKeyboard(const protocol::MsgHidKeyboard& msg) {
  bool all_zero = (msg.mods == 0);
  for (size_t i = 0; i < 6; ++i) {
    if (msg.keys[i] != 0) {
      all_zero = false;
      break;
    }
  }

  if (all_zero) {
    s_kbd.releaseAll();
    return;
  }

  KeyReport report{};
  report.modifiers = msg.mods;
  report.reserved = 0;
  memcpy(report.keys, msg.keys, 6);
  s_kbd.sendReport(&report);
}

void Output::applyMouse(const protocol::MsgHidMouse& msg) {
  int16_t dx = msg.dx;
  int16_t dy = msg.dy;
  int8_t wheel = msg.wheel;
  int8_t hwheel = msg.hwheel;

  do {
    const int8_t step_x = (dx > 127) ? 127 : (dx < -127 ? -127 : static_cast<int8_t>(dx));
    const int8_t step_y = (dy > 127) ? 127 : (dy < -127 ? -127 : static_cast<int8_t>(dy));
    if (step_x != 0 || step_y != 0 || wheel != 0 || hwheel != 0) {
      s_mouse.move(step_x, step_y, wheel, hwheel);
    }
    dx -= step_x;
    dy -= step_y;
    wheel = 0;
    hwheel = 0;
  } while (dx != 0 || dy != 0);

  const uint8_t changed = static_cast<uint8_t>(msg.buttons ^ _last_buttons);
  if (changed) {
    if (changed & protocol::MOUSE_BTN_LEFT) {
      (msg.buttons & protocol::MOUSE_BTN_LEFT) ? s_mouse.press(MOUSE_LEFT) : s_mouse.release(MOUSE_LEFT);
    }
    if (changed & protocol::MOUSE_BTN_RIGHT) {
      (msg.buttons & protocol::MOUSE_BTN_RIGHT) ? s_mouse.press(MOUSE_RIGHT) : s_mouse.release(MOUSE_RIGHT);
    }
    if (changed & protocol::MOUSE_BTN_MIDDLE) {
      (msg.buttons & protocol::MOUSE_BTN_MIDDLE) ? s_mouse.press(MOUSE_MIDDLE) : s_mouse.release(MOUSE_MIDDLE);
    }
    _last_buttons = msg.buttons;
  }
}

void Output::applyConsumer(const protocol::MsgHidConsumer& msg) {
  if (msg.usage_code == 0) {
    if (_last_consumer != 0) {
      s_consumer.release();
      _last_consumer = 0;
    }
    return;
  }

  if (msg.usage_code != _last_consumer) {
    if (_last_consumer != 0) {
      s_consumer.release();
    }
    s_consumer.press(msg.usage_code);
    _last_consumer = msg.usage_code;
  }
}

void Output::executeCmd(const protocol::MsgDongleCmd& cmd) {
  Serial.printf("[Cmd] phys=%u p1=%u p2=%u u32=%lu f32=%.2f\n",
                cmd.phys_out_type, cmd.p1, cmd.p2,
                static_cast<unsigned long>(cmd.u32), cmd.f32);
}

void Output::releaseAll() {
  s_kbd.releaseAll();

  if (_last_buttons & protocol::MOUSE_BTN_LEFT) s_mouse.release(MOUSE_LEFT);
  if (_last_buttons & protocol::MOUSE_BTN_RIGHT) s_mouse.release(MOUSE_RIGHT);
  if (_last_buttons & protocol::MOUSE_BTN_MIDDLE) s_mouse.release(MOUSE_MIDDLE);
  _last_buttons = 0;

  if (_last_consumer != 0) {
    s_consumer.release();
    _last_consumer = 0;
  }
}

void Output::tick(uint32_t now_ms, bool connected, uint8_t layout_id, uint8_t shift_depth,
                  uint32_t rx, uint32_t dropped) {
  if (static_cast<uint32_t>(now_ms - _last_log_ms) >= 1000) {
    _last_log_ms = now_ms;
    Serial.printf("[Status] link=%s layout=%u shift=%u rx=%lu drop=%lu\n",
                  connected ? "OK" : "LOST", layout_id, shift_depth,
                  static_cast<unsigned long>(rx), static_cast<unsigned long>(dropped));
  }
}