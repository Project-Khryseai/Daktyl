#include "Engine.h"
#include <string.h>

namespace daktyl {

bool Engine::TxQueue::push(const Step& s) {
  if (count >= TX_QUEUE_CAP) return false;
  buf[tail] = s;
  tail = static_cast<uint8_t>((tail + 1u) % TX_QUEUE_CAP);
  count++;
  return true;
}

bool Engine::TxQueue::pop(Step& out) {
  if (count == 0) return false;
  out = buf[head];
  head = static_cast<uint8_t>((head + 1u) % TX_QUEUE_CAP);
  count--;
  return true;
}

Engine::Engine(const Hal& hal)
  : hal_(hal) {
  memset(originLayer_, ORIGIN_NONE, sizeof(originLayer_));
}

bool Engine::validateLayout(const Layout& l) const {
  if (l.hookCount > MAX_HOOKS || l.stepCount > MAX_STEPS || l.blobUsed > MAX_BLOB_BYTES) {
    return false;
  }

  for (uint16_t i = 0; i < l.hookCount; ++i) {
    const HookDef& h = l.hooks[i];
    if (h.layer >= MAX_LAYERS) return false;
    if (static_cast<uint32_t>(h.stepOffset) + h.stepCount > l.stepCount) return false;
    if ((h.trigger == Trigger::PRESS || h.trigger == Trigger::RELEASE) && h.triggerArg >= NUM_BUTTONS) {
      return false;
    }
  }

  for (uint16_t i = 0; i < l.stepCount; ++i) {
    const Step& s = l.steps[i];
    switch (s.op) {
      case Op::I2C_WRITE:
      case Op::UART_WRITE:
        if (static_cast<uint32_t>(s.b) + s.c > l.blobUsed) return false;
        break;
      case Op::I2C_READ_REG:
        if (s.c >= MAX_REGS || s.val < 1 || s.val > 4) return false;
        break;
      case Op::I2C_WRITE_REG:
        {
          uint8_t len = static_cast<uint8_t>((s.flags >> 4) & 0x07u);
          if (s.c >= MAX_REGS || len < 1 || len > 4) return false;
          break;
        }
      case Op::GPIO_READ:
      case Op::UART_READ_BYTE:
        if (s.b >= MAX_REGS) return false;
        break;
      case Op::REG_SET:
      case Op::REG_AND:
      case Op::REG_OR:
      case Op::REG_XOR:
      case Op::REG_SHL:
      case Op::REG_SHR:
        if (s.a >= MAX_REGS) return false;
        if (s.flags == 1 && s.b >= MAX_REGS) return false;
        break;
      case Op::SKIP_IF_NOT:
        if (s.a >= MAX_REGS) return false;
        if ((s.flags & FLAG_VAR_VAL) && s.val >= MAX_REGS) return false;
        break;
      case Op::REG_LOG:
        if (s.a >= MAX_REGS) return false;
        break;
      case Op::STOP_HOOK:
        if (s.flags == FLAG_STOP_EXPLICIT && s.a >= l.hookCount) return false;
        break;
      case Op::LAYER_SET:
      case Op::LAYER_CLEAR:
      case Op::LAYER_TOGGLE:
        if (s.a < 1 || s.a >= MAX_LAYERS) return false;
        break;
      case Op::REG_ADD:
      case Op::REG_SUB:
      case Op::REG_MUL:
      case Op::REG_DIV:
      case Op::REG_MOD:
        if (s.a >= MAX_REGS) return false;
        if (s.flags == 1 && s.b >= MAX_REGS) return false;
        break;
      case Op::REG_CLAMP:
      case Op::REG_READ_INPUT:
        if (s.a >= MAX_REGS) return false;
        break;
      case Op::HMI_LED:
        if ((s.a >> 8) == 1) {
          if ((s.a & 0xFFu) >= MAX_REGS || s.b >= MAX_REGS || s.c >= MAX_REGS) return false;
        }
        break;
      case Op::HID_MOUSE_MOVE:
      case Op::HID_MOUSE_SCROLL:
        if (s.flags == 1 && (s.b >= MAX_REGS || s.c >= MAX_REGS)) return false;
        break;
      default:
        break;
    }
  }
  return true;
}

void Engine::resetRuntime(uint32_t now_ms) {
  if (hal_.hidReleaseAll) hal_.hidReleaseAll();
  txQueue_.clear();
  memset(hookStates_, 0, sizeof(hookStates_));
  memset(regs_, 0, sizeof(regs_));
  regValidMask_ = 0xFFFF;
  lastLayerMask_ = 0;
  layerMask_ = 1;
  memset(originLayer_, ORIGIN_NONE, sizeof(originLayer_));

  for (uint16_t i = 0; i < layout_.hookCount; ++i) {
    const HookDef& def = layout_.hooks[i];
    if (def.trigger == Trigger::PERIODIC && def.triggerArg > 0) {
      hookStates_[i].nextRunMs = now_ms + def.triggerArg;
    }
  }
}

// Starts a layout switch. tick() completes it once the ON_EXIT hooks are done.
bool Engine::loadLayout(const Layout& layout, uint32_t /*now_ms*/) {
  if (!validateLayout(layout)) return false;
  pending_ = layout;
  if (switching_) return true;  // already exiting, only the target changes
  switching_ = true;

  for (uint16_t i = 0; i < layout_.hookCount; ++i) stopHook(i);
  for (uint8_t l = 0; l < MAX_LAYERS; ++l) {
    if ((layerMask_ & (1u << l)) == 0) continue;
    const int32_t idx = findHook(l, Trigger::LAYER_EXIT, 0);
    if (idx >= 0) triggerHook(idx);
  }
  return true;
}

bool Engine::hooksRunning() const {
  for (uint16_t i = 0; i < layout_.hookCount; ++i) {
    if (hookStates_[i].active) return true;
  }
  return false;
}

void Engine::setReg(uint16_t idx, int32_t val, bool valid) {
  if (idx >= MAX_REGS) return;
  regs_[idx] = val;
  uint16_t bit = static_cast<uint16_t>(1u << idx);
  if (valid) {
    regValidMask_ |= bit;
  } else {
    regValidMask_ &= static_cast<uint16_t>(~bit);
  }
}

void Engine::stopHook(uint16_t idx) {
  if (idx >= layout_.hookCount) return;
  hookStates_[idx].active = 0;
  hookStates_[idx].pc = 0;
  hookStates_[idx].waitMs = 0;
  // For PERIODIC hooks, nextRunMs stays on schedule (cancels current run only).
}

int32_t Engine::findHook(uint8_t layer, Trigger trig, uint16_t btn) const {
  for (uint16_t i = 0; i < layout_.hookCount; ++i) {
    const HookDef& h = layout_.hooks[i];
    if (h.layer == layer && h.trigger == trig && h.triggerArg == btn) {
      return static_cast<int32_t>(i);
    }
  }
  return -1;
}

void Engine::triggerHook(uint16_t idx) {
  if (idx >= layout_.hookCount) return;
  const HookDef& def = layout_.hooks[idx];
  HookState& st = hookStates_[idx];
  if ((def.flags & FLAG_SUPPRESS) && st.active) return;
  st.active = 1;
  st.pc = 0;
  st.waitMs = 0;
}

void Engine::ingestSnapshot(const InputSnapshot& snap, uint32_t now_ms) {
  if (hasReceived_ && !deadmanFired_ && static_cast<int32_t>(snap.seq - prevInput_.seq) <= 0) {
    return;  // stale / out-of-order packet
  }

  hasReceived_ = true;
  deadmanFired_ = false;
  lastRxMs_ = now_ms;

  if (switching_) {
    prevInput_ = snap;
    lastTpFlags_ = snap.tpFlags;
    return;
  }

  uint32_t changed = prevInput_.buttons ^ snap.buttons;
  for (uint8_t btn = 0; btn < NUM_BUTTONS && changed != 0; ++btn) {
    uint32_t mask = 1u << btn;
    if ((changed & mask) == 0) continue;
    changed &= ~mask;

    bool pressed = (snap.buttons & mask) != 0;
    if (pressed) {
      for (int l = MAX_LAYERS - 1; l >= 0; --l) {
        if ((layerMask_ & (1u << l)) == 0) continue;
        int32_t pIdx = findHook(l, Trigger::PRESS, btn);
        int32_t rIdx = findHook(l, Trigger::RELEASE, btn);
        if (pIdx < 0 && rIdx < 0) continue;

        originLayer_[btn] = static_cast<uint8_t>(l);
        if (pIdx >= 0) triggerHook(pIdx);
        break;
      }
    } else {
      uint8_t orig = originLayer_[btn];
      if (orig != ORIGIN_NONE) {
        int32_t rIdx = findHook(orig, Trigger::RELEASE, btn);
        if (rIdx >= 0) triggerHook(rIdx);
        originLayer_[btn] = ORIGIN_NONE;
      }
    }
  }

  // Encoder 1 (index 0) is reserved for layout switching.
  // Only Encoder 2 (index 1) is exposed to user MacroScript hooks.
  encDelta_[0] = static_cast<int16_t>(snap.encCount[0] - prevInput_.encCount[0]);
  encDelta_[1] = static_cast<int16_t>(snap.encCount[1] - prevInput_.encCount[1]);
  if (encDelta_[1] != 0) {
    fireLayerTrigger(encDelta_[1] > 0 ? Trigger::ENC_CW : Trigger::ENC_CCW, 1);
    fireLayerTrigger(Trigger::ENC_CHANGE, 1);
  }

  // Joystick change (simple deadzone threshold ~2500 / 32767 ≈ 0.08)
  if (abs(snap.joyX - prevInput_.joyX) > 650 || abs(snap.joyY - prevInput_.joyY) > 650) {
    fireLayerTrigger(Trigger::JOY_CHANGE, 0);
  }

  // Trackpad delta & tap detection (quick press->release < 250 ms)
  const bool f0 = (snap.tpFlags & 0x01u) != 0;
  const bool f1 = (snap.tpFlags & 0x02u) != 0;
  const bool pf0 = (lastTpFlags_ & 0x01u) != 0;
  const bool pf1 = (lastTpFlags_ & 0x02u) != 0;

  if (f0 && pf0 && snap.tpId[0] == prevInput_.tpId[0]) {
    padDx_ = static_cast<int16_t>(snap.tpX[0] - prevInput_.tpX[0]);
    padDy_ = static_cast<int16_t>(snap.tpY[0] - prevInput_.tpY[0]);
  } else {
    padDx_ = padDy_ = 0;
  }

  if (f0 && !pf0) lastTpDownMs_[0] = now_ms;
  if (f1 && !pf1) lastTpDownMs_[1] = now_ms;
  if (!f0 && pf0 && (now_ms - lastTpDownMs_[0]) < 250u) {
    fireLayerTrigger(pf1 ? Trigger::PAD_TAP_2 : Trigger::PAD_TAP, 0);
  }
  if (snap.tpFlags != lastTpFlags_ || padDx_ != 0 || padDy_ != 0) {
    fireLayerTrigger(Trigger::PAD_CHANGE, 0);
  }
  lastTpFlags_ = snap.tpFlags;

  prevInput_ = snap;
}

bool Engine::isQueuedOutput(Op op) {
  switch (op) {
    case Op::HID_KEY_DOWN:
    case Op::HID_KEY_UP:
    case Op::HID_KEY_TAP:
    case Op::I2C_WRITE:
    case Op::I2C_WRITE_REG:
    case Op::UART_WRITE:
    case Op::REG_LOG:

    case Op::HID_MOUSE_MOVE:
    case Op::HID_MOUSE_SCROLL:
    case Op::HID_MOUSE_DOWN:
    case Op::HID_MOUSE_UP:
    case Op::HID_MOUSE_CLICK:
    case Op::HID_MEDIA:
    case Op::HMI_LED:
    case Op::HMI_BEEP:
      return true;
    default:
      return false;
  }
}

uint16_t Engine::clampPc(uint32_t pc, uint16_t stepCount) {
  return (pc > stepCount) ? stepCount : static_cast<uint16_t>(pc);
}

bool Engine::evalCmp(const Step& s) const {
  if (!isRegValid(static_cast<uint8_t>(s.a))) return false;
  const bool rhsIsVar = (s.flags & FLAG_VAR_VAL) != 0;
  if (rhsIsVar && !isRegValid(static_cast<uint8_t>(s.val))) return false;

  const int32_t r = regs_[s.a];
  const int32_t v = value(rhsIsVar, s.val);
  const uint32_t ur = static_cast<uint32_t>(r);
  const uint32_t uv = static_cast<uint32_t>(v);

  switch (static_cast<CmpOp>(s.flags & 0x07u)) {
    case CmpOp::EQ: return r == v;
    case CmpOp::NE: return r != v;
    case CmpOp::GT: return r > v;
    case CmpOp::LT: return r < v;
    case CmpOp::GTE: return r >= v;
    case CmpOp::LTE: return r <= v;
    case CmpOp::BIT_SET: return (ur & uv) == uv;
    case CmpOp::BIT_CLR: return (ur & uv) == 0;
    default: return false;
  }
}

bool Engine::enqueueOutput(const Step& s) {
  Step out = s;
  if (s.op == Op::I2C_WRITE_REG) {
    if (!isRegValid(static_cast<uint8_t>(s.c))) {
      return true;  // skip write of invalid sensor read rather than stalling
    }
    out.val = regs_[s.c];  // snapshot value at enqueue time
  } else if (s.op == Op::REG_LOG) {
    out.b = isRegValid(static_cast<uint8_t>(s.a)) ? 1u : 0u;
    out.val = (s.a < MAX_REGS) ? regs_[s.a] : 0;
  }
  if (s.op == Op::HID_MOUSE_MOVE || s.op == Op::HID_MOUSE_SCROLL) {
    out.flags = 0;
    out.b = static_cast<uint16_t>(static_cast<int16_t>(value((s.flags & FLAG_VAR_B) != 0 || s.flags == 1, static_cast<int16_t>(s.b))));
    out.c = static_cast<uint16_t>(static_cast<int16_t>(value((s.flags & FLAG_VAR_C) != 0 || s.flags == 1, static_cast<int16_t>(s.c))));
  } else if (s.op == Op::HMI_LED) {
    const bool legacyReg = (s.a >> 8) == 1;
    const uint16_t rawA = legacyReg ? (s.a & 0xFFu) : s.a;
    out.flags = 0;
    out.a = static_cast<uint16_t>(value((s.flags & FLAG_VAR_A) != 0 || legacyReg, rawA) & 0xFF);
    out.b = static_cast<uint16_t>(value((s.flags & FLAG_VAR_B) != 0 || legacyReg, s.b) & 0xFF);
    out.c = static_cast<uint16_t>(value((s.flags & FLAG_VAR_C) != 0 || legacyReg, s.c) & 0xFF);
  } else if (s.op == Op::HMI_BEEP) {
    out.flags = 0;
    out.a = static_cast<uint16_t>(value((s.flags & FLAG_VAR_A) != 0, s.a));
    out.val = value((s.flags & FLAG_VAR_VAL) != 0, s.val);
  }
  return txQueue_.push(out);
}

void Engine::execInline(uint16_t /*hookIdx*/, const HookDef& def, const Step& s) {
  switch (s.op) {
    case Op::NOP:
      break;

    case Op::STOP_HOOK:
      if (s.flags == FLAG_STOP_EXPLICIT) {
        stopHook(s.a);
      } else if (s.flags == FLAG_STOP_MATCH_PRESS) {
        int32_t pIdx = findHook(def.layer, Trigger::PRESS, def.triggerArg);
        if (pIdx >= 0) stopHook(static_cast<uint16_t>(pIdx));
      }
      break;

    case Op::LAYER_SET:
      layerMask_ |= static_cast<uint8_t>(1u << s.a);
      break;

    case Op::LAYER_CLEAR:
      layerMask_ &= static_cast<uint8_t>(~(1u << s.a));
      break;

    case Op::LAYER_TOGGLE:
      layerMask_ ^= static_cast<uint8_t>(1u << s.a);
      break;

    case Op::GPIO_MODE:
      {
        const uint8_t pin = static_cast<uint8_t>(value((s.flags & FLAG_VAR_A) != 0, s.a));
        const int32_t mode = value((s.flags & FLAG_VAR_VAL) != 0, s.val);
        if (hal_.gpioMode) hal_.gpioMode(pin, mode);
        break;
      }
    case Op::GPIO_SET:
      {
        const uint8_t pin = static_cast<uint8_t>(value((s.flags & FLAG_VAR_A) != 0, s.a));
        const int32_t lvl = value((s.flags & FLAG_VAR_VAL) != 0, s.val);
        if (hal_.gpioSet) hal_.gpioSet(pin, lvl != 0);
        break;
      }
    case Op::REG_SET:
      {
        const bool rhsIsVar = (s.flags & FLAG_VAR_VAL) != 0 || s.flags == 1;
        const int32_t v = value(rhsIsVar, rhsIsVar ? s.b : s.val);
        setReg(s.a, v, rhsIsVar ? isRegValid(static_cast<uint8_t>(s.b)) : true);
        break;
      }
    case Op::REG_CLAMP:
      {
        if (!isRegValid(static_cast<uint8_t>(s.a))) break;
        int32_t v = regs_[s.a];
        const int32_t lo = value((s.flags & FLAG_VAR_B) != 0, static_cast<int16_t>(s.b));
        const int32_t hi = value((s.flags & FLAG_VAR_C) != 0, static_cast<int16_t>(s.c));
        if (v < lo) v = lo;
        if (v > hi) v = hi;
        setReg(s.a, v, true);
        break;
      }

    case Op::GPIO_READ:
      if (hal_.gpioRead) {
        setReg(s.b, hal_.gpioRead(static_cast<uint8_t>(s.a)), true);
      } else {
        setReg(s.b, 0, false);
      }
      break;

    case Op::I2C_READ_REG:
      {
        uint8_t raw[4] = { 0 };
        uint8_t len = static_cast<uint8_t>(s.val);
        bool useReg = (s.flags & FLAG_I2C_USE_REG) != 0;
        bool bigEndian = (s.flags & FLAG_I2C_BIG_ENDIAN) != 0;
        bool signExt = (s.flags & FLAG_I2C_SIGN_EXT) != 0;

        bool ok = hal_.i2cReadReg && hal_.i2cReadReg(static_cast<uint8_t>(s.a & 0x7Fu), useReg, static_cast<uint8_t>(s.b & 0xFFu), raw, len);
        if (!ok) {
          setReg(s.c, 0, false);
          break;
        }

        uint32_t u = 0;
        if (bigEndian) {
          for (uint8_t i = 0; i < len; ++i) u = (u << 8) | raw[i];
        } else {
          for (uint8_t i = 0; i < len; ++i) u |= (static_cast<uint32_t>(raw[i]) << (8u * i));
        }
        if (signExt && len < 4) {
          uint32_t signBit = 1u << (len * 8u - 1u);
          if (u & signBit) u |= ~((signBit << 1u) - 1u);
        }
        setReg(s.c, static_cast<int32_t>(u), true);
        break;
      }

    case Op::UART_READ_BYTE:
      {
        int32_t v = hal_.uartReadByte ? hal_.uartReadByte(s.flags) : -1;
        // Valid bit cleared on empty RX so SKIP_IF_NOT fails closed instead of matching -1 bits.
        setReg(s.b, v, v >= 0);
        break;
      }

    case Op::REG_AND:
    case Op::REG_OR:
    case Op::REG_XOR:
    case Op::REG_SHL:
    case Op::REG_SHR:
      {
        if (!isRegValid(static_cast<uint8_t>(s.a))) break;
        uint32_t rhs = 0;
        if (s.flags == 1) {
          if (!isRegValid(static_cast<uint8_t>(s.b))) {
            setReg(s.a, 0, false);
            break;
          }
          rhs = static_cast<uint32_t>(regs_[s.b]);
        } else {
          rhs = static_cast<uint32_t>(s.val);
        }

        uint32_t lhs = static_cast<uint32_t>(regs_[s.a]);
        uint32_t res = 0;
        switch (s.op) {
          case Op::REG_AND: res = lhs & rhs; break;
          case Op::REG_OR: res = lhs | rhs; break;
          case Op::REG_XOR: res = lhs ^ rhs; break;
          case Op::REG_SHL: res = (rhs >= 32u) ? 0u : (lhs << rhs); break;
          case Op::REG_SHR: res = (rhs >= 32u) ? 0u : (lhs >> rhs); break;
          default: break;
        }
        setReg(s.a, static_cast<int32_t>(res), true);
        break;
      }
    case Op::REG_ADD:
    case Op::REG_SUB:
    case Op::REG_MUL:
    case Op::REG_DIV:
    case Op::REG_MOD:
      {
        if (!isRegValid(static_cast<uint8_t>(s.a))) break;
        int32_t rhs = (s.flags == 1) ? regs_[s.b] : s.val;
        if (s.flags == 1 && !isRegValid(static_cast<uint8_t>(s.b))) {
          setReg(s.a, 0, false);
          break;
        }
        int32_t lhs = regs_[s.a];
        int32_t res = 0;
        switch (s.op) {
          case Op::REG_ADD: res = lhs + rhs; break;
          case Op::REG_SUB: res = lhs - rhs; break;
          case Op::REG_MUL: res = lhs * rhs; break;
          case Op::REG_DIV: res = (rhs != 0) ? (lhs / rhs) : 0; break;
          case Op::REG_MOD: res = (rhs != 0) ? (lhs % rhs) : 0; break;
          default: break;
        }
        setReg(s.a, res, true);
        break;
      }

    case Op::REG_READ_INPUT:
      setReg(s.a, readInputSrc(static_cast<InputSrc>(s.b)), true);
      break;

    default:
      break;
  }
}

void Engine::drainTxQueue() {
  Step cmd{};
  for (uint8_t n = 0; n < TX_DRAIN_PER_TICK && txQueue_.pop(cmd); ++n) {
    switch (cmd.op) {
      case Op::HID_KEY_DOWN:
      case Op::HID_KEY_UP:
      case Op::HID_KEY_TAP:
        if (hal_.hidKey) hal_.hidKey(cmd.op, cmd.a);
        break;

      case Op::I2C_WRITE:
        if (hal_.i2cWrite) {
          hal_.i2cWrite(static_cast<uint8_t>(cmd.a & 0x7Fu), &layout_.blob[cmd.b], cmd.c);
        }
        break;

      case Op::I2C_WRITE_REG:
        if (hal_.i2cWrite) {
          uint8_t len = static_cast<uint8_t>((cmd.flags >> 4) & 0x07u);
          bool bigEndian = (cmd.flags & FLAG_I2C_BIG_ENDIAN) != 0;
          uint8_t buf[5];
          buf[0] = static_cast<uint8_t>(cmd.b & 0xFFu);
          uint32_t v = static_cast<uint32_t>(cmd.val);
          if (bigEndian) {
            for (uint8_t i = 0; i < len; ++i) {
              buf[1 + i] = static_cast<uint8_t>((v >> (8u * (len - 1u - i))) & 0xFFu);
            }
          } else {
            for (uint8_t i = 0; i < len; ++i) {
              buf[1 + i] = static_cast<uint8_t>((v >> (8u * i)) & 0xFFu);
            }
          }
          hal_.i2cWrite(static_cast<uint8_t>(cmd.a & 0x7Fu), buf, static_cast<uint16_t>(1u + len));
        }
        break;

      case Op::UART_WRITE:
        if (hal_.uartWrite) {
          hal_.uartWrite(cmd.flags, &layout_.blob[cmd.b], cmd.c);
        }
        break;

      case Op::REG_LOG:
        if (hal_.logReg) {
          hal_.logReg(cmd.flags, cmd.a, cmd.val, cmd.b != 0);
        }
        break;


      case Op::HID_MOUSE_MOVE:
        if (hal_.hidMouseMove) hal_.hidMouseMove(static_cast<int16_t>(cmd.b), static_cast<int16_t>(cmd.c));
        break;
      case Op::HID_MOUSE_SCROLL:
        if (hal_.hidMouseScroll) hal_.hidMouseScroll(static_cast<int16_t>(cmd.b), static_cast<int16_t>(cmd.c));
        break;
      case Op::HID_MOUSE_DOWN:
      case Op::HID_MOUSE_UP:
      case Op::HID_MOUSE_CLICK:
        if (hal_.hidMouseBtn) hal_.hidMouseBtn(cmd.op, static_cast<uint8_t>(cmd.a));
        break;
      case Op::HID_MEDIA:
        if (hal_.hidMedia) hal_.hidMedia(cmd.a);
        break;
      case Op::HMI_LED:
        if (hal_.hmiLed) hal_.hmiLed(cmd.flags, static_cast<uint8_t>(cmd.a), static_cast<uint8_t>(cmd.b), static_cast<uint8_t>(cmd.c));
        break;
      case Op::HMI_BEEP:
        if (hal_.hmiBeep) hal_.hmiBeep(cmd.a, static_cast<uint16_t>(cmd.val));
        break;

      default:
        break;
    }
  }
}

void Engine::tick(uint32_t dtMs, uint32_t now_ms) {
  // Failsafe: the handheld has been silent for too long.
  if (!switching_ && hasReceived_ && !deadmanFired_ && (now_ms - lastRxMs_ > DEADMAN_TIMEOUT_MS)) {
    deadmanFired_ = true;
    memset(originLayer_, ORIGIN_NONE, sizeof(originLayer_));
    prevInput_.buttons = 0;
    txQueue_.clear();
    for (uint16_t i = 0; i < layout_.hookCount; ++i) {
      if (layout_.hooks[i].trigger != Trigger::PERIODIC) {
        stopHook(i);
      }
    }
    if (hal_.hidReleaseAll) hal_.hidReleaseAll();
    if (hal_.safeOutputs) hal_.safeOutputs();
    layerMask_ = 1;  // drop all shift layers; their ON_EXIT hooks run below
  }

  // Start ON_ENTER / ON_EXIT hooks for layers that changed since the last tick.
  if (!switching_) handleLayerChanges();

  for (uint16_t h = 0; h < layout_.hookCount; ++h) {
    const HookDef& def = layout_.hooks[h];
    HookState& st = hookStates_[h];

    st.waitMs = (st.waitMs > dtMs) ? (st.waitMs - dtMs) : 0u;

    const bool layerOn = (layerMask_ & (1u << def.layer)) != 0;
    if (!switching_ && def.trigger == Trigger::PERIODIC && layerOn && !st.active && def.triggerArg > 0) {
      if (static_cast<int32_t>(now_ms - st.nextRunMs) >= 0) {
        st.active = 1;
        st.pc = 0;
        st.waitMs = 0;
        st.nextRunMs = now_ms + def.triggerArg;
      }
    }
    runHook(h);
  }

  drainTxQueue();
  if (switching_ && !hooksRunning() && txQueue_.count == 0) {
    layout_ = pending_;
    resetRuntime(now_ms);  // the new ON_ENTER runs on the next tick
    switching_ = false;
  }
}


// Runs one hook until it finishes, hits a DELAY, or uses up its step budget.
void Engine::runHook(uint16_t h) {
  const HookDef& def = layout_.hooks[h];
  HookState& st = hookStates_[h];

  uint8_t budget = STEP_BUDGET_PER_HOOK;
  while (st.active && st.waitMs == 0 && budget-- > 0) {
    if (st.pc >= def.stepCount) {
      st.active = 0;
      break;
    }

    const Step& s = layout_.steps[def.stepOffset + st.pc];

    if (s.op == Op::WAIT_MS) {
      const int32_t ms = value((s.flags & FLAG_VAR_VAL) != 0, s.val);
      st.waitMs = (ms > 0) ? static_cast<uint32_t>(ms) : 0u;
      st.pc++;
      if (st.waitMs > 0) break;
      continue;
    }

    if (s.op == Op::SKIP) {
      st.pc = clampPc(static_cast<uint32_t>(st.pc) + 1u + s.b, def.stepCount);
      continue;
    }

    if (s.op == Op::SKIP_IF_NOT) {
      uint32_t nextPc = static_cast<uint32_t>(st.pc) + 1u;
      if (!evalCmp(s)) nextPc += s.b;
      st.pc = clampPc(nextPc, def.stepCount);
      continue;
    }

    if (isQueuedOutput(s.op)) {
      if (!enqueueOutput(s)) break;  // queue full: retry this step later
      st.pc++;
      continue;
    }

    execInline(h, def, s);
    if (!st.active) break;  // the hook stopped itself
    st.pc++;
  }

  if (st.pc >= def.stepCount) st.active = 0;
}


void Engine::fireLayerTrigger(Trigger trig, uint16_t arg) {
  for (int l = MAX_LAYERS - 1; l >= 0; --l) {
    if ((layerMask_ & (1u << l)) == 0) continue;
    int32_t idx = findHook(static_cast<uint8_t>(l), trig, arg);
    if (idx >= 0) {
      triggerHook(static_cast<uint16_t>(idx));
      break;
    }
  }
}

int32_t Engine::readInputSrc(InputSrc src) const {
  switch (src) {
    case InputSrc::JOY_X: return prevInput_.joyX;
    case InputSrc::JOY_Y: return prevInput_.joyY;
    case InputSrc::ENC1_D: return encDelta_[0];
    case InputSrc::ENC2_D: return encDelta_[1];
    case InputSrc::PAD_CNT: return ((prevInput_.tpFlags & 1u) ? 1 : 0) + ((prevInput_.tpFlags & 2u) ? 1 : 0);
    case InputSrc::PAD_X: return prevInput_.tpX[0];
    case InputSrc::PAD_Y: return prevInput_.tpY[0];
    case InputSrc::PAD_DX: return padDx_;
    case InputSrc::PAD_DY: return padDy_;
    case InputSrc::BTN_MASK: return static_cast<int32_t>(prevInput_.buttons);
  }
  return 0;
}



void Engine::handleLayerChanges() {
  const uint8_t changed = layerMask_ ^ lastLayerMask_;
  lastLayerMask_ = layerMask_;

  for (uint8_t l = 0; l < MAX_LAYERS; ++l) {
    if ((changed & (1u << l)) == 0) continue;
    const bool entered = (layerMask_ & (1u << l)) != 0;
    const int32_t idx = findHook(l, entered ? Trigger::LAYER_ENTER : Trigger::LAYER_EXIT, 0);
    if (idx >= 0) triggerHook(idx);
  }
}

int32_t Engine::value(bool isVar, int32_t raw) const {
  return isVar ? regs_[raw & 0x0F] : raw;  // raw is a number or a register index
}

}  // namespace daktyl