#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include "Comm.h"

static QueueHandle_t s_status_queue = nullptr;

static void handleStatusPacket(const uint8_t* data, int len) {
  if (!s_status_queue || !data || len != static_cast<int>(sizeof(StatusPacket))) {
    return;
  }
  StatusPacket pkt{};
  memcpy(&pkt, data, sizeof(pkt));
  xQueueSend(s_status_queue, &pkt, 0);
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void onEspNowRecv(const esp_now_recv_info_t* /*info*/, const uint8_t* data, int len) {
  handleStatusPacket(data, len);
}
#else
static void onEspNowRecv(const uint8_t* /*mac*/, const uint8_t* data, int len) {
  handleStatusPacket(data, len);
}
#endif

bool Comm::begin(const uint8_t dongle_mac[6]) {
  static constexpr uint8_t kBroadcast[6] = { 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF };
  memcpy(_peer_mac, dongle_mac ? dongle_mac : kBroadcast, 6);

  if (!s_status_queue) {
    s_status_queue = xQueueCreate(8, sizeof(StatusPacket));
    if (!s_status_queue) return false;
  }

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);  // avoid modem-sleep TX latency spikes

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

  _ready = true;
  return true;
}

bool Comm::sendSnapshot(InputSnapshot& snap) {
  if (!_ready) {
    ++_tx_fail;
    return false;
  }

  snap.seq = ++_seq;
  const esp_err_t err = esp_now_send(
    _peer_mac,
    reinterpret_cast<const uint8_t*>(&snap),
    sizeof(snap));
  if (err != ESP_OK) {
    ++_tx_fail;
    return false;
  }
  ++_tx_ok;
  return true;
}

bool Comm::popStatus(StatusPacket& out) {
  if (!s_status_queue) return false;
  if (xQueueReceive(s_status_queue, &out, 0) != pdTRUE) return false;
  ++_rx_status;
  return true;
}