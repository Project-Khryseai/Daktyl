#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include "Comm.h"

static QueueHandle_t s_rx_queue = nullptr;

static void handlePacket(const uint8_t* data, int len) {
  if (!s_rx_queue || len <= 0 || static_cast<size_t>(len) > protocol::MAX_PACKET_SIZE) {
    return;
  }

  RxFrame frame{};
  frame.len = static_cast<uint8_t>(len);
  memcpy(frame.data, data, frame.len);
  xQueueSend(s_rx_queue, &frame, 0);
}

#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
static void onEspNowRecv(const esp_now_recv_info_t* /*info*/, const uint8_t* data, int len) {
  handlePacket(data, len);
}
#else
static void onEspNowRecv(const uint8_t* /*mac*/, const uint8_t* data, int len) {
  handlePacket(data, len);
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