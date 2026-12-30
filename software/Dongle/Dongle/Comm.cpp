#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include "Comm.h"

static QueueHandle_t s_rx_queue = nullptr;

static void handlePacket(const uint8_t* src_mac, const uint8_t* data, int len) {
  if (!s_rx_queue || !data || len <= 0 || static_cast<size_t>(len) > protocol::MAX_PACKET_SIZE) {
    return;
  }

  RxFrame frame{};
  if (src_mac) {
    memcpy(frame.src_mac, src_mac, 6);
  }
  frame.len = static_cast<uint8_t>(len);
  memcpy(frame.data, data, frame.len);
  xQueueSend(s_rx_queue, &frame, 0);
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void onEspNowRecv(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  handlePacket(info ? info->src_addr : nullptr, data, len);
}
#else
static void onEspNowRecv(const uint8_t* mac, const uint8_t* data, int len) {
  handlePacket(mac, data, len);
}
#endif

bool Comm::begin() {
  if (!s_rx_queue) {
    s_rx_queue = xQueueCreate(16, sizeof(RxFrame));
    if (!s_rx_queue) {
      return false;
    }
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // avoids modem-sleep RX latency spikes

  const esp_err_t ch_err = esp_wifi_set_channel(protocol::ESP_NOW_CHANNEL, WIFI_SECOND_CHAN_NONE);
  if (ch_err != ESP_OK) {
    Serial.printf("[Comm] Set channel failed: %d\n", ch_err);
  }

  if (esp_now_init() != ESP_OK) {
    Serial.println("[Comm] esp_now_init failed");
    return false;
  }

  if (esp_now_register_recv_cb(onEspNowRecv) != ESP_OK) {
    Serial.println("[Comm] register_recv_cb failed");
    return false;
  }

  return true;
}

bool Comm::pop(RxFrame& out) {
  return s_rx_queue && (xQueueReceive(s_rx_queue, &out, 0) == pdTRUE);
}

bool Comm::popSnapshot(InputSnapshot& out, uint8_t* src_mac_out) {
  RxFrame frame{};
  while (pop(frame)) {
    if (frame.len == sizeof(InputSnapshot)) {
      memcpy(&out, frame.data, sizeof(InputSnapshot));
      if (src_mac_out) {
        memcpy(src_mac_out, frame.src_mac, 6);
      }
      return true;
    }
  }
  return false;
}

void Comm::updatePeer(const uint8_t mac[6]) {
  if (_has_peer && memcmp(_peer_mac, mac, 6) == 0) return;
  if (_has_peer && esp_now_is_peer_exist(_peer_mac)) esp_now_del_peer(_peer_mac);
  esp_now_peer_info_t peer{};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = protocol::ESP_NOW_CHANNEL;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) == ESP_OK) {
    memcpy(_peer_mac, mac, 6);
    _has_peer = true;
  }
}

void Comm::setConfigAp(bool enable, const char* ssid, const char* pass) {
  if (enable == _ap_on) return;
  _ap_on = enable;
  if (enable) {
    WiFi.mode(WIFI_AP_STA);
    WiFi.setSleep(false);
    WiFi.softAP(ssid, pass, protocol::ESP_NOW_CHANNEL);
  } else {
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
    WiFi.setSleep(false);
    esp_wifi_set_channel(protocol::ESP_NOW_CHANNEL, WIFI_SECOND_CHAN_NONE);
  }
}

bool Comm::sendRaw(const void* data, size_t len) {
  return _has_peer && esp_now_send(_peer_mac, static_cast<const uint8_t*>(data), len) == ESP_OK;
}
