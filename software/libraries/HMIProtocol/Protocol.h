#pragma once
#include <stdint.h>
#include <stddef.h>

namespace protocol
{
    constexpr uint8_t PROTOCOL_VERSION = 1;

    constexpr uint8_t ESP_NOW_CHANNEL = 1;
    constexpr uint32_t HEARTBEAT_INTERVAL_MS = 50;
    constexpr uint32_t FAILSAFE_TIMEOUT_MS = 250;
    constexpr size_t MAX_PACKET_SIZE = 32;

    enum MsgType : uint8_t
    {
        MSG_HEARTBEAT = 0x01,
        MSG_HID_KEYBOARD = 0x02,
        MSG_HID_MOUSE = 0x03,
        MSG_HID_CONSUMER = 0x04,
        MSG_DONGLE_CMD = 0x05
    };

    enum DongleCmdPhys : uint8_t
    {
        CMD_UART_WRITE = 0x01,
        CMD_I2C_WRITE = 0x02,
        CMD_GPIO_SET = 0x03,
        CMD_GPIO_PULSE = 0x04
    };

    enum MouseBtn : uint8_t
    {
        MOUSE_BTN_LEFT = 1 << 0,
        MOUSE_BTN_RIGHT = 1 << 1,
        MOUSE_BTN_MIDDLE = 1 << 2,
    };

    enum KeyMod : uint8_t
    {
        MOD_LCTRL = 1 << 0,
        MOD_LSHIFT = 1 << 1,
        MOD_LALT = 1 << 2,
        MOD_LGUI = 1 << 3,
        MOD_RCTRL = 1 << 4,
        MOD_RSHIFT = 1 << 5,
        MOD_RALT = 1 << 6,
        MOD_RGUI = 1 << 7,
    };

    enum KeyCode : uint8_t
    {
        PROTO_KEY_NONE = 0x00,

        PROTO_KEY_F1 = 0x3A,
        PROTO_KEY_F2 = 0x3B,
        PROTO_KEY_F3 = 0x3C,
        PROTO_KEY_F4 = 0x3D,
        PROTO_KEY_F5 = 0x3E,
        PROTO_KEY_F6 = 0x3F,
        PROTO_KEY_F7 = 0x40,
        PROTO_KEY_F8 = 0x41,
        PROTO_KEY_F9 = 0x42,
        PROTO_KEY_F10 = 0x43,
        PROTO_KEY_F11 = 0x44,
        PROTO_KEY_F12 = 0x45,
    };

    enum ConsumerKey : uint16_t
    {
        CONSUMER_NONE = 0x0000,
        CONSUMER_BRIGHT_UP = 0x006F,
        CONSUMER_BRIGHT_DOWN = 0x0070,
        CONSUMER_NEXT = 0x00B5,
        CONSUMER_PREV = 0x00B6,
        CONSUMER_STOP = 0x00B7,
        CONSUMER_PLAY_PAUSE = 0x00CD,
        CONSUMER_MUTE = 0x00E2,
        CONSUMER_VOL_UP = 0x00E9,
        CONSUMER_VOL_DOWN = 0x00EA,
    };
// Optimisation
#pragma pack(push, 1)

    struct Header
    {
        uint8_t version;
        uint8_t type;
        uint16_t seq;
    };

    struct MsgHeartbeat
    {
        Header hdr;
        uint8_t layout_id;
        uint8_t shift_depth;
    };

    struct MsgHidKeyboard
    {
        Header hdr;
        uint8_t mods;
        uint8_t keys[6];
    };

    struct MsgHidMouse
    {
        Header hdr;
        int16_t dx;
        int16_t dy;
        int8_t wheel;
        int8_t hwheel;
        uint8_t buttons;
    };

    // For media keys
    struct MsgHidConsumer
    {
        Header hdr;
        uint16_t usage_code;
    };

    struct MsgDongleCmd
    {
        Header hdr;
        uint8_t phys_out_type;

        // Just input arguments for the execution function
        uint8_t p1;
        uint8_t p2;
        uint8_t pad;
        uint32_t u32;
        float f32;
    };

#pragma pack(pop)

}