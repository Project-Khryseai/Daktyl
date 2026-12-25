#include <Protocol.h>
#include <seqTracker.h>
#include <string.h>
#include "Comm.h"
#include "Output.h"



static Comm comm;
static Output output;
static protocol::SeqTracker seq_tracker(protocol::FAILSAFE_TIMEOUT_MS);

static uint8_t active_layout = 0;
static uint8_t active_shift = 0;
static uint32_t rx_count = 0;

static size_t expectedSize(uint8_t type) {
  switch (type) {
    case protocol::MSG_HEARTBEAT: return sizeof(protocol::MsgHeartbeat);
    case protocol::MSG_HID_KEYBOARD: return sizeof(protocol::MsgHidKeyboard);
    case protocol::MSG_HID_MOUSE: return sizeof(protocol::MsgHidMouse);
    case protocol::MSG_HID_CONSUMER: return sizeof(protocol::MsgHidConsumer);
    case protocol::MSG_DONGLE_CMD: return sizeof(protocol::MsgDongleCmd);
    default: return 0;
  }
}

void setup() {
  output.begin();
  Serial.begin(115200);

  const uint32_t t0 = millis();
  while (!Serial && static_cast<uint32_t>(millis() - t0) < 2000) {}

  if (!comm.begin()) {
    Serial.println("[Dongle] Comm init failed!");
  } else {
    Serial.println("[Dongle] Ready.");
  }
}

void loop() {
  const uint32_t now = millis();
  RxFrame frame;

  while (comm.pop(frame)) {
    if (frame.len < sizeof(protocol::Header)) continue;

    protocol::Header hdr{};
    memcpy(&hdr, frame.data, sizeof(hdr));
    if (hdr.version != protocol::PROTOCOL_VERSION) continue;

    const size_t expected = expectedSize(hdr.type);
    if (expected == 0 || frame.len != expected) continue;

    if (!seq_tracker.accept(hdr.seq, now)) continue;
    ++rx_count;

    switch (hdr.type) {
      case protocol::MSG_HEARTBEAT:
        {
          protocol::MsgHeartbeat msg{};
          memcpy(&msg, frame.data, sizeof(msg));
          active_layout = msg.layout_id;
          active_shift = msg.shift_depth;
          break;
        }
      case protocol::MSG_HID_KEYBOARD:
        {
          protocol::MsgHidKeyboard msg{};
          memcpy(&msg, frame.data, sizeof(msg));
          output.applyKeyboard(msg);
          break;
        }
      case protocol::MSG_HID_MOUSE:
        {
          protocol::MsgHidMouse msg{};
          memcpy(&msg, frame.data, sizeof(msg));
          output.applyMouse(msg);
          break;
        }
      case protocol::MSG_HID_CONSUMER:
        {
          protocol::MsgHidConsumer msg{};
          memcpy(&msg, frame.data, sizeof(msg));
          output.applyConsumer(msg);
          break;
        }
      case protocol::MSG_DONGLE_CMD:
        {
          protocol::MsgDongleCmd msg{};
          memcpy(&msg, frame.data, sizeof(msg));
          output.executeCmd(msg);
          break;
        }
      default:
        break;
    }
  }

  if (seq_tracker.pollFailsafe(now)) {
    output.releaseAll();
    Serial.println("[Failsafe] LINK LOST -> releaseAll");
  }

  output.tick(now, seq_tracker.isConnected(), active_layout, active_shift,
              rx_count, seq_tracker.getDroppedCount());
}