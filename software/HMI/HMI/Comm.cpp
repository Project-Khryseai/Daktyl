#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include "Comm.h"

bool Comm::begin(const uint8_t dongle_mac[6]) {
  memcpy(_peer_mac, dongle_mac, 6);

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);

  const esp_err_t ch_err = esp_wifi_set_channel(protocol::ESP_NOW_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (ch_err != ESP_OK) {
    Serial.printf("[Comm] Set channel failed: %d\n", ch_err);
  }

  if (esp_now_init() != ESP_OK) {
    Serial.println("[Comm] esp_now_init failed");
    return false;
  }

  esp_now_peer_info_t peer{};
  memcpy(peer.peer_addr, _peer_mac, 6);
  peer.channel = protocol::ESP_NOW_CHANNEL;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;

  const esp_err_t peer_err = esp_now_add_peer(&peer);
  if (peer_err != ESP_OK) {
    Serial.printf("[Comm] add_peer failed: %d\n", peer_err);
    return false;
  }

  return true;
}

void Comm::fillHeader(protocol::Header& hdr, protocol::MsgType type) {
  hdr.version = protocol::PROTOCOL_VERSION;
  hdr.type = static_cast<uint8_t>(type);
  hdr.seq = _seq++;
}

bool Comm::sendBytes(const void* data, size_t len) {
  const esp_err_t err = esp_now_send(_peer_mac, static_cast<const uint8_t*>(data), len);
  if (err != ESP_OK) {
    ++_tx_fail;
    return false;
  }
  return true;
}

bool Comm::sendHeartbeat(uint8_t layout_id, uint8_t shift_depth) {
  protocol::MsgHeartbeat msg{};
  fillHeader(msg.hdr, protocol::MSG_HEARTBEAT);
  msg.layout_id = layout_id;
  msg.shift_depth = shift_depth;
  return sendBytes(&msg, sizeof(msg));
}

bool Comm::sendKeyboard(uint8_t mods, const uint8_t keys[6]) {
  protocol::MsgHidKeyboard msg{};
  fillHeader(msg.hdr, protocol::MSG_HID_KEYBOARD);
  msg.mods = mods;
  if (keys) {
    memcpy(msg.keys, keys, 6);
  }
  return sendBytes(&msg, sizeof(msg));
}

bool Comm::sendMouse(int16_t dx, int16_t dy, int8_t wheel, int8_t hwheel, uint8_t buttons) {
  protocol::MsgHidMouse msg{};
  fillHeader(msg.hdr, protocol::MSG_HID_MOUSE);
  msg.dx = dx;
  msg.dy = dy;
  msg.wheel = wheel;
  msg.hwheel = hwheel;
  msg.buttons = buttons;
  return sendBytes(&msg, sizeof(msg));
}

bool Comm::sendConsumer(uint16_t usage_code) {
  protocol::MsgHidConsumer msg{};
  fillHeader(msg.hdr, protocol::MSG_HID_CONSUMER);
  msg.usage_code = usage_code;
  return sendBytes(&msg, sizeof(msg));
}

bool Comm::sendCmd(protocol::DongleCmdPhys phys, uint8_t p1, uint8_t p2, uint32_t u32, float f32) {
  protocol::MsgDongleCmd msg{};
  fillHeader(msg.hdr, protocol::MSG_DONGLE_CMD);
  msg.phys_out_type = static_cast<uint8_t>(phys);
  msg.p1 = p1;
  msg.p2 = p2;
  msg.u32 = u32;
  msg.f32 = f32;
  return sendBytes(&msg, sizeof(msg));
}