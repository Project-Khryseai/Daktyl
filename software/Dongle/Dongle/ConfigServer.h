#pragma once
#include <stdint.h>
#include <stddef.h>
#include <WebServer.h>
#include <LayoutFormat.h>

namespace daktyl {

struct ConfigStatus {
  bool link_connected = false;
  bool deadman_fired = false;
  uint8_t layer_mask = 1;
  uint32_t rx_count = 0;
  uint32_t drop_count = 0;
  const char* layout_source = "DEFAULT";
  uint32_t buttons = 0;
  int32_t regs[MAX_REGS] = {};
};

struct ConfigSaveResult {
  bool ok = false;
  uint32_t crc32 = 0;
  size_t free_entries = 0;
};

struct ConfigHooks {
  // Returns pointer to active 4744-byte Layout (valid for duration of call).
  const Layout* (*getLayout)() = nullptr;
  // Returns current runtime snapshot for /api/status.
  ConfigStatus (*getStatus)() = nullptr;
  // Allowed GPIO pin bitmask (for UI informational display).
  uint64_t allowed_gpio_mask = 0;
  // Updates Output::setConfigGating(config_mode, live_hid, live_phys).
  void (*setGating)(bool config_mode, bool live_hid, bool live_phys) = nullptr;
  // Enables/disables the SoftAP (via Comm::setConfigAp).
  void (*setApEnabled)(bool enable, const char* ssid, const char* pass) = nullptr;
  // Applies candidate layout into Engine + active RAM copy; returns false if invalid.
  bool (*applyLayout)(const Layout& candidate, const char* source) = nullptr;
  // Persists active RAM layout to NVS.
  ConfigSaveResult (*saveNvs)() = nullptr;
  // Reloads layout from NVS into Engine + RAM.
  bool (*reloadNvs)() = nullptr;
  // Restores built-in DEFAULT layout in RAM.
  void (*loadDefault)() = nullptr;
  // Clears NVS layout slot; writes remaining free entries.
  bool (*clearNvs)(size_t* free_entries_out) = nullptr;
  // Copies up to max_lines recent strings (oldest->newest) from HID/Phys log rings.
  size_t (*readHidLog)(const char** out_ptrs, size_t max_lines) = nullptr;
  size_t (*readPhysLog)(const char** out_ptrs, size_t max_lines) = nullptr;
  ConfigSaveResult (*saveSlot)(uint8_t slot, const Layout& lay, const char* name, const uint8_t rgb[3]) = nullptr;
  bool (*clearSlot)(uint8_t slot) = nullptr;
  void (*writeLayoutsJson)(char* dst, size_t cap) = nullptr;
  bool (*triggerCalibrate)() = nullptr;
  bool (*saveSource)(uint8_t slot, const String& text) = nullptr;
  String (*readSource)(uint8_t slot) = nullptr;
};

class ConfigServer {
public:
  static constexpr const char* AP_SSID = "Daktyl-Config";
  static constexpr const char* AP_PASS = "daktyl123";
  static constexpr uint16_t HTTP_PORT = 80;

  explicit ConfigServer(const ConfigHooks& hooks);

  void begin();
  void setEnabled(bool enable);
  bool isEnabled() const {
    return _enabled;
  }
  bool liveHid() const {
    return _live_hid;
  }
  bool livePhys() const {
    return _live_phys;
  }

  // Call every loop() iteration (no-op when disabled).
  void tick(uint32_t now_ms);

private:
  void registerRoutes();
  void sendJson(int code, const char* json);
  void sendError(int code, const char* msg);
  void sendStatusJson();

  void handleRoot();
  void handleStatus();
  void handleMode();
  void handleExit();
  void handleGetLayout();
  void handlePostLayoutDone();
  void handlePostLayoutUpload();
  void handleSave();
  void handleReload();
  void handleDefault();
  void handleClear();
  void handleLayouts();
  void handleCalibrate();

  ConfigHooks _hooks;
  WebServer _server;
  bool _routes_ready = false;
  bool _enabled = false;
  bool _live_hid = false;
  bool _live_phys = false;
  bool _exit_pending = false;
  uint32_t _exit_at_ms = 0;

  // Upload state for binary-safe multipart/form-data POST /api/layout
  Layout _rx_layout{};
  size_t _upload_len = 0;
  bool _upload_overflow = false;
  bool _upload_aborted = false;
  bool _upload_seen = false;
};

}  // namespace daktyl