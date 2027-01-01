#pragma once
#include <stdint.h>
#include <stddef.h>

namespace daktyl
{

  static constexpr uint32_t LAYOUT_MAGIC = 0x4C544B44u; // "DKTL"
  static constexpr uint16_t LAYOUT_VERSION = 0x0400;    // v4: mouse/media, HMI LED/BEEP, analog/enc/pad triggers, math ALU

  static constexpr uint16_t MAX_HOOKS = 64;
  static constexpr uint16_t MAX_STEPS = 256;
  static constexpr uint16_t MAX_BLOB_BYTES = 1024;
  static constexpr uint16_t MAX_REGS = 16;
  static constexpr uint8_t NUM_BUTTONS = 32;
  static constexpr uint8_t MAX_LAYERS = 8;
  static constexpr uint8_t ORIGIN_NONE = 0xFF;
  static constexpr uint8_t FLAG_SUPPRESS = 1u << 0;

  // I2C flag bits (shared BIG_ENDIAN bit across read and write ops)
  static constexpr uint8_t FLAG_I2C_USE_REG = 1u << 0;    // I2C_READ_REG
  static constexpr uint8_t FLAG_I2C_BIG_ENDIAN = 1u << 1; // I2C_READ_REG & I2C_WRITE_REG
  static constexpr uint8_t FLAG_I2C_SIGN_EXT = 1u << 2;   // I2C_READ_REG

  // STOP_HOOK flags
  static constexpr uint8_t FLAG_STOP_EXPLICIT = 0;    // stop hook index s.a
  static constexpr uint8_t FLAG_STOP_MATCH_PRESS = 1; // stop PRESS hook on same (layer, triggerArg)

  // HMI_LED target flags (matches StatusPacket)
  static constexpr uint8_t FLAG_LED_RGB1 = 1u << 0; // layout indicator LED
  static constexpr uint8_t FLAG_LED_RGB2 = 1u << 1; // user LED

  // High bits of Step::flags: operand is a register index instead of immediate
  static constexpr uint8_t FLAG_VAR_A   = 1u << 5;
  static constexpr uint8_t FLAG_VAR_B   = 1u << 6;
  static constexpr uint8_t FLAG_VAR_C   = 1u << 7;
  static constexpr uint8_t FLAG_VAR_VAL = 1u << 3; // only for ops that don't use bit 3 (e.g. WAIT_MS, HMI_BEEP, GPIO_SET)

  // REG_READ_INPUT sources (stored in s.b)
  enum class InputSrc : uint16_t
  {
    JOY_X = 0, // -32767..32767 (or scaled in UI/MAP)
    JOY_Y = 1,
    ENC1_D = 2, // delta since last snapshot
    ENC2_D = 3,
    PAD_CNT = 4, // 0..2
    PAD_X = 5,
    PAD_Y = 6,
    PAD_DX = 7,
    PAD_DY = 8,
    BTN_MASK = 9,
  };

  constexpr uint8_t i2cWriteRegFlags(uint8_t len, bool bigEndian)
  {
    return static_cast<uint8_t>(((len & 0x07u) << 4) | (bigEndian ? FLAG_I2C_BIG_ENDIAN : 0u));
  }

  enum class Trigger : uint8_t
  {
    PRESS = 0,   // triggerArg = buttonId (0..31)
    RELEASE,     // triggerArg = buttonId (0..31)
    PERIODIC,    // triggerArg = periodMs
    HOLD,        // triggerArg = buttonId (0..31)
    ENC_CW,      // triggerArg = encoder index (0 or 1)
    ENC_CCW,     // triggerArg = encoder index (0 or 1)
    ENC_CHANGE,  // triggerArg = encoder index (0 or 1)
    JOY_CHANGE,  // triggerArg = 0
    PAD_CHANGE,  // triggerArg = 0
    PAD_TAP,     // triggerArg = 0 (1-finger tap)
    PAD_TAP_2,   // triggerArg = 0 (2-finger tap)
    LAYER_ENTER, // triggerArg = 0
    LAYER_EXIT,  // triggerArg = 0
  };

  enum class CmpOp : uint8_t
  {
    EQ = 0,
    NE,
    GT,
    LT,
    GTE,
    LTE,
    BIT_SET,
    BIT_CLR,
  };

  enum class Op : uint8_t
  {
    NOP = 0,

    // Timing & forward-only flow
    WAIT_MS,     // val = delay ms
    SKIP,        // b = steps to skip forward
    SKIP_IF_NOT, // flags = CmpOp, a = reg, b = skipCount, val = imm32 (fails closed if invalid)
    STOP_HOOK,   // flags = FLAG_STOP_*, a = hookIdx (when explicit). Cancels active/waiting run.

    // Layers (bit 0 pinned on as base layer; operates on 1..7)
    LAYER_SET,    // a = layer
    LAYER_CLEAR,  // a = layer
    LAYER_TOGGLE, // a = layer

    // Queued HID Keyboard outputs
    HID_KEY_DOWN, // a = (mods << 8) | hidUsageId
    HID_KEY_UP,   // a = (mods << 8) | hidUsageId
    HID_KEY_TAP,  // a = (mods << 8) | hidUsageId

    // Queued local bus / debug outputs
    I2C_WRITE,     // a = 7-bit addr, b = blobOffset, c = len
    I2C_WRITE_REG, // flags = i2cWriteRegFlags(len, be), a = addr, b = regAddr, c = srcReg
    UART_WRITE,    // flags = uartIdx (0=Serial1, 1=Serial2), b = blobOffset, c = len
    REG_LOG,       // flags = channel, a = reg (snapshots value & valid bit at enqueue time)

    // Inline local I/O & reads
    GPIO_MODE,      // a = pin, val = Arduino pinMode constant
    GPIO_SET,       // a = pin, val = 0/1
    GPIO_READ,      // a = pin, b = dstReg
    I2C_READ_REG,   // flags = USE_REG | BIG_ENDIAN | SIGN_EXT, a = addr, b = regAddr, c = dstReg, val = len(1..4)
    UART_READ_BYTE, // flags = uartIdx, b = dstReg (writes 0..255 valid, or -1 invalid if empty)

    // Registers & bitwise ALU (a = dstReg; flags=0 uses imm val, flags=1 uses regs[b])
    REG_SET,
    REG_AND,
    REG_OR,
    REG_XOR,
    REG_SHL,
    REG_SHR,

    // --- v4 additions ---
    // Queued HID Mouse & Consumer outputs
    //   flags=0: immediate (b = int16 dx/wheel, c = int16 dy/hwheel)
    //   flags=1: register  (b = regX/regWheel, c = regY/regHwheel)
    HID_MOUSE_MOVE,
    HID_MOUSE_SCROLL,
    HID_MOUSE_DOWN,  // a = mouse btn mask (1=LEFT, 2=RIGHT, 4=MIDDLE)
    HID_MOUSE_UP,    // a = mouse btn mask
    HID_MOUSE_CLICK, // a = mouse btn mask
    HID_MEDIA,       // a = consumer control usage code

    // Queued HMI feedback (sent via StatusPacket over ESP-NOW)
    //   HMI_LED:  flags = FLAG_LED_RGB1 | FLAG_LED_RGB2
    //             a = (srcMode<<8)|r  if srcMode==0 (imm): a=r, b=g, c=b
    //                                 if srcMode==1 (reg): a=(1<<8)|regR, b=regG, c=regB
    HMI_LED,
    HMI_BEEP, // a = freqHz, val = durationMs

    // Inline math ALU (a = dstReg; flags=0 uses imm val, flags=1 uses regs[b])
    REG_ADD,
    REG_SUB,
    REG_MUL,
    REG_DIV,
    REG_MOD,

    // Inline helpers
    REG_CLAMP,      // a = dstReg, b = min (int16), c = max (int16)
    REG_READ_INPUT, // a = dstReg, b = InputSrc enum value
  };

  struct Step
  {
    Op op;
    uint8_t flags;
    uint16_t a;
    uint16_t b;
    uint16_t c;
    int32_t val;
  };

  struct HookDef
  {
    uint8_t layer;
    Trigger trigger;
    uint8_t flags; // FLAG_SUPPRESS
    uint8_t holdTime;
    uint16_t triggerArg; // buttonId (0..31), periodMs for PERIODIC, or encIdx (0..1)
    uint16_t stepOffset; // index into Layout::steps[]
    uint16_t stepCount;
  };

  struct Layout
  {
    HookDef hooks[MAX_HOOKS];
    Step steps[MAX_STEPS];
    uint8_t blob[MAX_BLOB_BYTES];
    uint16_t hookCount;
    uint16_t stepCount;
    uint16_t blobUsed;
    uint16_t reserved; // explicit padding for deterministic CRC/memcmp
  };

  // Optional storage envelope for NVS / SD persistence.
  struct LayoutImage
  {
    uint32_t magic;
    uint16_t version;
    uint16_t reserved;
    Layout layout;
    uint32_t crc32; // CRC-32 over all preceding bytes
  };

  static_assert(sizeof(Step) == 12, "Step size mismatch");
  static_assert(sizeof(HookDef) == 10, "HookDef size mismatch");
  static_assert(sizeof(Layout) == 4744, "Layout size mismatch");

  inline uint32_t crc32Step(uint32_t crc, const uint8_t *d, size_t n)
  {
    for (size_t i = 0; i < n; ++i)
    {
      crc ^= d[i];
      for (int b = 0; b < 8; ++b)
      {
        crc = (crc >> 1) ^ (0xEDB88320u & static_cast<uint32_t>(-static_cast<int32_t>(crc & 1u)));
      }
    }
    return crc;
  }

  inline uint32_t computeLayoutImageCrc(const LayoutImage &img)
  {
    const uint8_t *raw = reinterpret_cast<const uint8_t *>(&img);
    uint32_t c = 0xFFFFFFFFu;
    c = crc32Step(c, raw, offsetof(LayoutImage, crc32));
    return ~c;
  }

  inline bool validateLayoutImageHeader(const LayoutImage &img)
  {
    return img.magic == LAYOUT_MAGIC &&
           img.version == LAYOUT_VERSION &&
           computeLayoutImageCrc(img) == img.crc32;
  }

} // namespace daktyl