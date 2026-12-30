#pragma once
#include <stdint.h>

namespace protocol
{

  class SeqTracker
  {
  private:
    uint32_t _timeout_ms;
    bool _initialized = false;
    bool _connected = false;
    uint32_t _last_seq = 0;
    uint32_t _last_rx_ms = 0;
    uint32_t _dropped = 0;
    uint32_t _accepted = 0;

    bool isTimedOut(uint32_t now_ms) const
    {
      return _initialized && static_cast<uint32_t>(now_ms - _last_rx_ms) > _timeout_ms;
    }

  public:
    explicit SeqTracker(uint32_t timeout_ms) : _timeout_ms(timeout_ms) {}

    bool accept(uint32_t seq, uint32_t now_ms)
    {
      if (!_initialized || isTimedOut(now_ms))
      {
        _initialized = true;
        _connected = true;
        _last_seq = seq;
        _last_rx_ms = now_ms;
        ++_accepted;
        return true;
      }

      int32_t delta = static_cast<int32_t>(seq - _last_seq);
      if (delta <= 0)
      {
        return false;
      }

      _dropped += static_cast<uint32_t>(delta - 1);
      _last_seq = seq;
      _last_rx_ms = now_ms;
      ++_accepted;
      return true;
    }

    bool pollFailsafe(uint32_t now_ms)
    {
      if (_connected && isTimedOut(now_ms))
      {
        _connected = false;
        return true;
      }
      return false;
    }

    bool isConnected() const { return _connected; }
    uint32_t getDroppedCount() const { return _dropped; }
    uint32_t getAcceptedCount() const { return _accepted; }
    uint32_t getLastSeq() const { return _last_seq; }
  };

} // namespace protocol
