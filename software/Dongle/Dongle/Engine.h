#pragma once
#include <stdint.h>
#include <Protocol.h>
#include <LayoutFormat.h>

namespace daktyl {

static constexpr uint8_t TX_QUEUE_CAP = 32;
static constexpr uint8_t STEP_BUDGET_PER_HOOK = 16;
static constexpr uint8_t TX_DRAIN_PER_TICK = 8;
static constexpr uint32_t DEADMAN_TIMEOUT_MS = 250;

struct HookState {
  uint32_t waitMs;
  uint32_t nextRunMs;
  uint16_t pc;
  uint8_t active;
  uint8_t reserved;
};

static_assert(sizeof(HookState) == 12, "HookState size mismatch");

struct Hal {
  void (*gpioMode)(uint8_t pin, int32_t mode) = nullptr;
  void (*gpioSet)(uint8_t pin, bool level) = nullptr;
  int32_t (*gpioRead)(uint8_t pin) = nullptr;
  bool (*i2cWrite)(uint8_t addr, const uint8_t* data, uint16_t len) = nullptr;
  bool (*i2cReadReg)(uint8_t addr, bool useReg, uint8_t reg, uint8_t* out, uint8_t len) = nullptr;
  void (*uartWrite)(uint8_t idx, const uint8_t* data, uint16_t len) = nullptr;
  int32_t (*uartReadByte)(uint8_t idx) = nullptr;
  void (*hidKey)(Op op, uint16_t keycode) = nullptr;
  void (*hidReleaseAll)() = nullptr;
  void (*safeOutputs)() = nullptr;
  void (*logReg)(uint8_t channel, uint16_t reg, int32_t value, bool valid) = nullptr;

  void (*hidMouseMove)(int16_t dx, int16_t dy) = nullptr;
  void (*hidMouseScroll)(int16_t wheel, int16_t hwheel) = nullptr;
  void (*hidMouseBtn)(Op op, uint8_t btnMask) = nullptr;
  void (*hidMedia)(uint16_t usage) = nullptr;
  void (*hmiLed)(uint8_t flags, uint8_t r, uint8_t g, uint8_t b) = nullptr;
  void (*hmiBeep)(uint16_t freqHz, uint16_t durationMs) = nullptr;
};

class Engine {
public:
  explicit Engine(const Hal& hal);

  // Validates bounds once upfront; returns false without replacing current layout if invalid.
  bool loadLayout(const Layout& layout, uint32_t now_ms);

  // Call for each InputSnapshot drained from the ESP-NOW RX queue (inside the engine task).
  void ingestSnapshot(const InputSnapshot& snap, uint32_t now_ms);

  // Drive at 1 kHz (or pass elapsed ms since last call).
  void tick(uint32_t dtMs, uint32_t now_ms);

  // Introspection helpers for status logs / debugging / future StatusPacket
  uint8_t layerMask() const {
    return layerMask_;
  }
  int32_t reg(uint8_t idx) const {
    return (idx < MAX_REGS) ? regs_[idx] : 0;
  }
  bool isRegValid(uint8_t idx) const {
    return (idx < MAX_REGS) && ((regValidMask_ & (1u << idx)) != 0);
  }
  bool deadmanFired() const {
    return deadmanFired_;
  }
  const InputSnapshot& lastInput() const {
    return prevInput_;
  }

private:
  struct TxQueue {
    Step buf[TX_QUEUE_CAP];
    uint8_t head = 0;
    uint8_t tail = 0;
    uint8_t count = 0;

    void clear() {
      head = tail = count = 0;
    }
    bool push(const Step& s);
    bool pop(Step& out);
  };

  int32_t value(bool isVar, int32_t raw) const;
  bool validateLayout(const Layout& l) const;
  void resetRuntime(uint32_t now_ms);
  void setReg(uint16_t idx, int32_t val, bool valid);
  void stopHook(uint16_t idx);
  int32_t findHook(uint8_t layer, Trigger trig, uint16_t btn) const;
  void triggerHook(uint16_t idx);
  bool evalCmp(const Step& s) const;
  bool enqueueOutput(const Step& s);
  void execInline(uint16_t hookIdx, const HookDef& def, const Step& s);
  void drainTxQueue();
  static bool isQueuedOutput(Op op);
  static uint16_t clampPc(uint32_t pc, uint16_t stepCount);

  void runHook(uint16_t idx);

  void fireLayerTrigger(Trigger trig, uint16_t arg);
  int32_t readInputSrc(InputSrc src) const;

  int16_t encDelta_[2] = { 0, 0 };
  int16_t padDx_ = 0;
  int16_t padDy_ = 0;
  uint8_t lastTpFlags_ = 0;
  uint32_t lastTpDownMs_[2] = { 0, 0 };

  void handleLayerChanges();

  uint8_t lastLayerMask_ = 0;

  Hal hal_;
  Layout layout_{};
  HookState hookStates_[MAX_HOOKS]{};
  int32_t regs_[MAX_REGS]{};
  uint16_t regValidMask_ = 0;
  uint8_t layerMask_ = 1;
  uint8_t originLayer_[NUM_BUTTONS]{};
  InputSnapshot prevInput_{};
  uint32_t lastRxMs_ = 0;
  bool hasReceived_ = false;
  bool deadmanFired_ = false;
  TxQueue txQueue_{};

  Layout pending_{};  // next layout, waiting for ON_EXIT to finish
  bool switching_ = false;
  bool hooksRunning() const;
};

}  // namespace daktyl
