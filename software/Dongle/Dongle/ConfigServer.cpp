#include <Arduino.h>
#include <WiFi.h>
#include <Protocol.h>
#include <stdio.h>
#include <string.h>
#include "ConfigServer.h"
#include "Webpage.h"

namespace daktyl {

namespace {

// Appends a JSON-escaped string into dst[0..cap-1], returning updated offset.
size_t appendJsonStr(char* dst, size_t cap, size_t pos, const char* s) {
  if (pos + 2 >= cap) return pos;
  dst[pos++] = '"';
  if (s) {
    for (; *s != '\0' && pos + 6 < cap; ++s) {
      const unsigned char c = static_cast<unsigned char>(*s);
      if (c == '"' || c == '\\') {
        dst[pos++] = '\\';
        dst[pos++] = static_cast<char>(c);
      } else if (c == '\n') {
        dst[pos++] = '\\';
        dst[pos++] = 'n';
      } else if (c == '\r') {
        dst[pos++] = '\\';
        dst[pos++] = 'r';
      } else if (c == '\t') {
        dst[pos++] = '\\';
        dst[pos++] = 't';
      } else if (c >= 0x20u && c < 0x7Fu) {
        dst[pos++] = static_cast<char>(c);
      } else {
        dst[pos++] = '?';
      }
    }
  }
  if (pos + 1 < cap) dst[pos++] = '"';
  dst[pos] = '\0';
  return pos;
}

size_t appendLogArray(char* dst, size_t cap, size_t pos,
                      size_t (*reader)(const char**, size_t)) {
  const char* ptrs[12]{};
  const size_t n = reader ? reader(ptrs, 12) : 0;
  if (pos + 2 >= cap) return pos;
  dst[pos++] = '[';
  for (size_t i = 0; i < n; ++i) {
    if (i > 0 && pos + 1 < cap) dst[pos++] = ',';
    pos = appendJsonStr(dst, cap, pos, ptrs[i]);
  }
  if (pos + 1 < cap) dst[pos++] = ']';
  dst[pos] = '\0';
  return pos;
}

size_t appendAllowedGpio(char* dst, size_t cap, size_t pos, uint64_t mask) {
  if (pos + 2 >= cap) return pos;
  dst[pos++] = '[';
  bool first = true;
  for (uint8_t p = 0; p < 64 && pos + 5 < cap; ++p) {
    if ((mask & (1ULL << p)) == 0) continue;
    if (!first) dst[pos++] = ',';
    first = false;
    const int w = snprintf(dst + pos, cap - pos, "%u", p);
    if (w > 0) pos += static_cast<size_t>(w);
  }
  if (pos + 1 < cap) dst[pos++] = ']';
  dst[pos] = '\0';
  return pos;
}

// Static scratch buffer keeps large JSON off loopTask's 8 KB stack.
char s_json_buf[2560];

}  // namespace

ConfigServer::ConfigServer(const ConfigHooks& hooks)
  : _hooks(hooks), _server(HTTP_PORT) {}

void ConfigServer::begin() {
  if (_routes_ready) return;
  registerRoutes();
  _routes_ready = true;
}

void ConfigServer::registerRoutes() {
  _server.on("/", HTTP_GET, [this]() {
    handleRoot();
  });
  _server.on("/api/status", HTTP_GET, [this]() {
    handleStatus();
  });
  _server.on("/api/mode", HTTP_POST, [this]() {
    handleMode();
  });
  _server.on("/api/exit", HTTP_POST, [this]() {
    handleExit();
  });
  _server.on("/api/layout", HTTP_GET, [this]() {
    handleGetLayout();
  });
  _server.on(
    "/api/layout", HTTP_POST,
    [this]() {
      handlePostLayoutDone();
    },
    [this]() {
      handlePostLayoutUpload();
    });
  _server.on("/api/layouts", HTTP_GET, [this]() {
    handleLayouts();
  });
  _server.on("/api/save", HTTP_POST, [this]() {
    handleSave();
  });
  _server.on("/api/reload", HTTP_POST, [this]() {
    handleReload();
  });
  _server.on("/api/default", HTTP_POST, [this]() {
    handleDefault();
  });
  _server.on("/api/clear", HTTP_POST, [this]() {
    handleClear();
  });
  _server.on("/api/calibrate", HTTP_POST, [this]() {
    handleCalibrate();
  });
  _server.on("/api/source", HTTP_GET, [this]() {
    const int slot = _server.arg("slot").toInt();
    const String text = _hooks.readSource ? _hooks.readSource(slot) : String();
    if (text.length() == 0) {
      sendError(404, "No source for this slot");
      return;
    }
    _server.send(200, "text/plain; charset=utf-8", text);
  });
  _server.onNotFound([this]() {
    sendError(404, "Not found");
  });
}

void ConfigServer::setEnabled(bool enable) {
  if (!_routes_ready) begin();
  if (enable == _enabled) return;

  _enabled = enable;
  _exit_pending = false;
  _live_hid = false;
  _live_phys = false;

  if (enable) {
    if (_hooks.setGating) _hooks.setGating(true, false, false);
    if (_hooks.setApEnabled) _hooks.setApEnabled(true, AP_SSID, AP_PASS);
    _server.begin();
    Serial.printf("[CFG ] AP ON  ssid=\"%s\" pass=\"%s\" ch=%u url=http://%s/\n",
                  AP_SSID, AP_PASS, protocol::ESP_NOW_CHANNEL,
                  WiFi.softAPIP().toString().c_str());
    Serial.println("[CFG ] dry-run gating ON (live_hid=0 live_phys=0)");
  } else {
    _server.stop();
    if (_hooks.setApEnabled) _hooks.setApEnabled(false, AP_SSID, AP_PASS);
    if (_hooks.setGating) _hooks.setGating(false, false, false);
    Serial.println("[CFG ] AP OFF — live outputs resumed");
  }
}

void ConfigServer::tick(uint32_t now_ms) {
  if (!_enabled) return;
  _server.handleClient();
  if (_exit_pending && static_cast<int32_t>(now_ms - _exit_at_ms) >= 0) {
    setEnabled(false);
  }
}

void ConfigServer::sendJson(int code, const char* json) {
  _server.sendHeader("Cache-Control", "no-store");
  _server.send(code, "application/json", json);
}

void ConfigServer::sendError(int code, const char* msg) {
  size_t pos = static_cast<size_t>(snprintf(s_json_buf, sizeof(s_json_buf), "{\"ok\":false,\"error\":"));
  pos = appendJsonStr(s_json_buf, sizeof(s_json_buf), pos, msg);
  if (pos + 2 < sizeof(s_json_buf)) {
    s_json_buf[pos++] = '}';
    s_json_buf[pos] = '\0';
  }
  sendJson(code, s_json_buf);
}

void ConfigServer::sendStatusJson() {
  ConfigStatus st{};
  if (_hooks.getStatus) st = _hooks.getStatus();
  const Layout* lay = _hooks.getLayout ? _hooks.getLayout() : nullptr;

  uint8_t mac[6]{};
  WiFi.macAddress(mac);
  char mac_str[18];
  snprintf(mac_str, sizeof(mac_str), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  const String ip_str = WiFi.softAPIP().toString();

  int w = snprintf(
    s_json_buf, sizeof(s_json_buf),
    "{\"ok\":true,\"ap\":%s,\"ip\":\"%s\",\"mac\":\"%s\",\"link\":%s,"
    "\"deadman\":%s,\"layers\":%u,\"rx\":%lu,\"drop\":%lu,\"btns\":%lu,"
    "\"live_hid\":%s,\"live_phys\":%s,\"hooks\":%u,\"steps\":%u,\"blob\":%u,\"source\":",
    _enabled ? "true" : "false",
    ip_str.c_str(),
    mac_str,
    st.link_connected ? "true" : "false",
    st.deadman_fired ? "true" : "false",
    st.layer_mask,
    static_cast<unsigned long>(st.rx_count),
    static_cast<unsigned long>(st.drop_count),
    static_cast<unsigned long>(st.buttons),
    _live_hid ? "true" : "false",
    _live_phys ? "true" : "false",
    lay ? lay->hookCount : 0u,
    lay ? lay->stepCount : 0u,
    lay ? lay->blobUsed : 0u);
  size_t pos = (w > 0) ? static_cast<size_t>(w) : 0;

  pos = appendJsonStr(s_json_buf, sizeof(s_json_buf), pos, st.layout_source);

  pos += snprintf(s_json_buf + pos, sizeof(s_json_buf) - pos, ",\"usr\":[");
  for (uint8_t i = 0; i < MAX_REGS; ++i) {
    pos += snprintf(s_json_buf + pos, sizeof(s_json_buf) - pos, "%s%ld",
                    i ? "," : "", static_cast<long>(st.regs[i]));
  }
  pos += snprintf(s_json_buf + pos, sizeof(s_json_buf) - pos, "]");

  w = snprintf(s_json_buf + pos, sizeof(s_json_buf) - pos, ",\"allowed_gpio\":");
  if (w > 0) pos += static_cast<size_t>(w);
  pos = appendAllowedGpio(s_json_buf, sizeof(s_json_buf), pos, _hooks.allowed_gpio_mask);

  w = snprintf(s_json_buf + pos, sizeof(s_json_buf) - pos, ",\"hid_log\":");
  if (w > 0) pos += static_cast<size_t>(w);
  pos = appendLogArray(s_json_buf, sizeof(s_json_buf), pos, _hooks.readHidLog);

  w = snprintf(s_json_buf + pos, sizeof(s_json_buf) - pos, ",\"phys_log\":");
  if (w > 0) pos += static_cast<size_t>(w);
  pos = appendLogArray(s_json_buf, sizeof(s_json_buf), pos, _hooks.readPhysLog);

  if (pos + 2 < sizeof(s_json_buf)) {
    s_json_buf[pos++] = '}';
    s_json_buf[pos] = '\0';
  }
  sendJson(200, s_json_buf);
}

void ConfigServer::handleRoot() {
  _server.sendHeader("Cache-Control", "no-store");
  _server.send_P(200, "text/html; charset=utf-8", kIndexHtml, kIndexHtmlLen);
}

void ConfigServer::handleStatus() {
  sendStatusJson();
}

void ConfigServer::handleMode() {
  if (_server.hasArg("live_hid")) {
    _live_hid = (_server.arg("live_hid") == "1" || _server.arg("live_hid") == "true");
  }
  if (_server.hasArg("live_phys")) {
    _live_phys = (_server.arg("live_phys") == "1" || _server.arg("live_phys") == "true");
  }
  if (_hooks.setGating) _hooks.setGating(true, _live_hid, _live_phys);
  Serial.printf("[CFG ] gating live_hid=%d live_phys=%d\n",
                _live_hid ? 1 : 0, _live_phys ? 1 : 0);
  sendStatusJson();
}

void ConfigServer::handleExit() {
  _exit_pending = true;
  _exit_at_ms = millis() + 250u;
  sendJson(200, "{\"ok\":true}");
}

void ConfigServer::handleGetLayout() {
  const Layout* lay = _hooks.getLayout ? _hooks.getLayout() : nullptr;
  if (!lay) {
    sendError(500, "No active layout");
    return;
  }
  _server.sendHeader("Cache-Control", "no-store");
  _server.setContentLength(sizeof(Layout));
  _server.send(200, "application/octet-stream", "");
  _server.sendContent(reinterpret_cast<const char*>(lay), sizeof(Layout));
}

void ConfigServer::handlePostLayoutUpload() {
  HTTPUpload& up = _server.upload();
  if (up.status == UPLOAD_FILE_START) {
    memset(&_rx_layout, 0, sizeof(_rx_layout));
    _upload_len = 0;
    _upload_overflow = false;
    _upload_aborted = false;
    _upload_seen = true;
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (_upload_overflow || _upload_aborted) return;
    if (_upload_len + up.currentSize > sizeof(Layout)) {
      _upload_overflow = true;
      return;
    }
    uint8_t* dst = reinterpret_cast<uint8_t*>(&_rx_layout);
    memcpy(dst + _upload_len, up.buf, up.currentSize);
    _upload_len += up.currentSize;
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    _upload_aborted = true;
  }
}



void ConfigServer::handlePostLayoutDone() {
  const bool seen = _upload_seen;
  const bool aborted = _upload_aborted;
  const bool overflow = _upload_overflow;
  const size_t got = _upload_len;
  _upload_seen = false;

  if (!seen || aborted) {
    sendError(400, "Missing or aborted layout upload (use multipart field 'layout')");
    return;
  }
  if (overflow || got != sizeof(Layout)) {
    snprintf(s_json_buf, sizeof(s_json_buf),
             "{\"ok\":false,\"error\":\"Expected %u bytes, got %u%s\"}",
             static_cast<unsigned>(sizeof(Layout)),
             static_cast<unsigned>(got),
             overflow ? "+" : "");
    sendJson(400, s_json_buf);
    return;
  }

  uint8_t slot = 0;
  if (_server.hasArg("slot")) {
    const int s = _server.arg("slot").toInt();
    if (s >= 0 && s < 32) slot = static_cast<uint8_t>(s);
  }

  if (!_hooks.applyLayout || !_hooks.applyLayout(_rx_layout, "WEB")) {
    sendError(400, "Engine rejected layout (bounds or opcode check failed)");
    return;
  }

  const bool want_save = _server.hasArg("save") && (_server.arg("save") == "1" || _server.arg("save") == "true");
  if (want_save) {
    String name = _server.hasArg("name") ? _server.arg("name") : "UNNAMED";
    uint8_t rgb[3] = { 154, 11, 173 };
    if (_server.hasArg("rgb")) {
      int r = 154, g = 11, b = 173;
      if (sscanf(_server.arg("rgb").c_str(), "%d,%d,%d", &r, &g, &b) == 3) {
        rgb[0] = static_cast<uint8_t>(constrain(r, 0, 255));
        rgb[1] = static_cast<uint8_t>(constrain(g, 0, 255));
        rgb[2] = static_cast<uint8_t>(constrain(b, 0, 255));
      }
    }

    const ConfigSaveResult sr = _hooks.saveSlot
                                  ? _hooks.saveSlot(slot, _rx_layout, name.c_str(), rgb)
                                  : (_hooks.saveNvs ? _hooks.saveNvs() : ConfigSaveResult{});
    if (!sr.ok) {
      sendError(500, "Applied to RAM, but save failed");
      return;
    }
    if (_server.hasArg("source") && !(_hooks.saveSource && _hooks.saveSource(slot, _server.arg("source")))) {
      sendError(500, "Layout saved, but source was not");
      return;
    }
    snprintf(s_json_buf, sizeof(s_json_buf),
             "{\"ok\":true,\"saved\":true,\"slot\":%u,\"hooks\":%u,\"steps\":%u,\"blob\":%u,"
             "\"crc\":\"0x%08lX\",\"free_entries\":%u}",
             slot, _rx_layout.hookCount, _rx_layout.stepCount, _rx_layout.blobUsed,
             static_cast<unsigned long>(sr.crc32),
             static_cast<unsigned>(sr.free_entries));
    sendJson(200, s_json_buf);
    return;
  }

  snprintf(s_json_buf, sizeof(s_json_buf),
           "{\"ok\":true,\"saved\":false,\"slot\":%u,\"hooks\":%u,\"steps\":%u,\"blob\":%u}",
           slot, _rx_layout.hookCount, _rx_layout.stepCount, _rx_layout.blobUsed);
  sendJson(200, s_json_buf);
}

void ConfigServer::handleClear() {
  uint8_t slot = 0;
  if (_server.hasArg("slot")) {
    const int s = _server.arg("slot").toInt();
    if (s >= 0 && s < 32) slot = static_cast<uint8_t>(s);
  }
  size_t free_ent = 0;
  const bool ok = _hooks.clearSlot
                    ? _hooks.clearSlot(slot)
                    : (_hooks.clearNvs ? _hooks.clearNvs(&free_ent) : false);
  if (!ok) {
    sendError(500, "Clear failed");
    return;
  }
  snprintf(s_json_buf, sizeof(s_json_buf),
           "{\"ok\":true,\"slot\":%u,\"free_entries\":%u}",
           slot, static_cast<unsigned>(free_ent));
  sendJson(200, s_json_buf);
}

void ConfigServer::handleLayouts() {
  if (!_hooks.writeLayoutsJson) {
    sendError(501, "Catalog callback not wired");
    return;
  }
  _hooks.writeLayoutsJson(s_json_buf, sizeof(s_json_buf));
  sendJson(200, s_json_buf);
}

void ConfigServer::handleCalibrate() {
  if (!_hooks.triggerCalibrate || !_hooks.triggerCalibrate()) {
    sendError(500, "Failed to send calibrate command to HMI");
    return;
  }
  sendJson(200, "{\"ok\":true}");
}

void ConfigServer::handleSave() {
  const ConfigSaveResult sr = _hooks.saveNvs ? _hooks.saveNvs() : ConfigSaveResult{};
  if (!sr.ok) {
    sendError(500, "Save failed");
    return;
  }
  snprintf(s_json_buf, sizeof(s_json_buf),
           "{\"ok\":true,\"crc\":\"0x%08lX\",\"free_entries\":%u}",
           static_cast<unsigned long>(sr.crc32),
           static_cast<unsigned>(sr.free_entries));
  sendJson(200, s_json_buf);
}

void ConfigServer::handleReload() {
  if (!_hooks.reloadNvs || !_hooks.reloadNvs()) {
    sendError(404, "No valid layout in storage");
    return;
  }
  sendJson(200, "{\"ok\":true}");
}

void ConfigServer::handleDefault() {
  if (_hooks.loadDefault) _hooks.loadDefault();
  sendJson(200, "{\"ok\":true}");
}

}  // namespace daktyl