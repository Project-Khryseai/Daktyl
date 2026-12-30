#include "LayoutStore.h"
#include <LittleFS.h>
#include <Arduino.h>
#include <string.h>
#include <stdio.h>

namespace daktyl {

static constexpr const char* kDir     = "/layouts";
static constexpr const char* kCatalog = "/layouts/catalog.bin";

void LayoutStore::slotPath(uint8_t slot, char* buf, size_t len) {
  snprintf(buf, len, "%s/%02u.bin", kDir, slot);
}

bool LayoutStore::begin() {
  if (!LittleFS.begin(true)) {
    Serial.println("[LayoutStore] LittleFS mount failed");
    return false;
  }
  mounted_ = true;
  if (!LittleFS.exists(kDir)) {
    LittleFS.mkdir(kDir);
  }
  if (!loadCatalog()) {
    memset(meta_, 0, sizeof(meta_));
    // Default slot 0 metadata so there is always a valid BASE slot
    strncpy(meta_[0].name, "BASE", sizeof(meta_[0].name) - 1);
    meta_[0].rgb[0] = 154;
    meta_[0].rgb[1] = 11;
    meta_[0].rgb[2] = 173;
    meta_[0].used   = false;
    saveCatalog();
  }
  return true;
}

bool LayoutStore::saveCatalog() {
  if (!mounted_) return false;
  File f = LittleFS.open(kCatalog, "w");
  if (!f) return false;
  size_t w = f.write(reinterpret_cast<const uint8_t*>(meta_), sizeof(meta_));
  f.close();
  return w == sizeof(meta_);
}

bool LayoutStore::loadCatalog() {
  if (!mounted_ || !LittleFS.exists(kCatalog)) return false;
  File f = LittleFS.open(kCatalog, "r");
  if (!f || f.size() != sizeof(meta_)) {
    if (f) f.close();
    return false;
  }
  size_t r = f.read(reinterpret_cast<uint8_t*>(meta_), sizeof(meta_));
  f.close();
  return r == sizeof(meta_);
}

bool LayoutStore::saveSlot(uint8_t slot, const Layout& layout, const char* name, const uint8_t rgb[3]) {
  if (!mounted_ || slot >= MAX_LAYOUT_SLOTS) return false;

  LayoutImage img{};
  img.magic   = LAYOUT_MAGIC;
  img.version = LAYOUT_VERSION;
  img.layout  = layout;
  img.crc32   = computeLayoutImageCrc(img);

  char path[32];
  slotPath(slot, path, sizeof(path));
  File f = LittleFS.open(path, "w");
  if (!f) return false;
  size_t w = f.write(reinterpret_cast<const uint8_t*>(&img), sizeof(img));
  f.close();
  if (w != sizeof(img)) return false;

  auto& m = meta_[slot];
  memset(m.name, 0, sizeof(m.name));
  strncpy(m.name, (name && name[0]) ? name : "UNNAMED", sizeof(m.name) - 1);
  if (rgb) {
    m.rgb[0] = rgb[0];
    m.rgb[1] = rgb[1];
    m.rgb[2] = rgb[2];
  }
  m.used = true;
  return saveCatalog();
}

bool LayoutStore::loadSlot(uint8_t slot, Layout& out) {
  if (!mounted_ || slot >= MAX_LAYOUT_SLOTS) return false;

  char path[32];
  slotPath(slot, path, sizeof(path));
  if (!LittleFS.exists(path)) return false;

  File f = LittleFS.open(path, "r");
  if (!f || f.size() != sizeof(LayoutImage)) {
    if (f) f.close();
    return false;
  }

  LayoutImage img{};
  size_t r = f.read(reinterpret_cast<uint8_t*>(&img), sizeof(img));
  f.close();
  if (r != sizeof(img) || !validateLayoutImageHeader(img)) {
    Serial.printf("[LayoutStore] Slot %u CRC/header invalid\n", slot);
    return false;
  }
  out = img.layout;
  return true;
}

static String sourcePath(uint8_t slot) {
  return String(kDir) + "/" + slot + ".txt";
}

bool LayoutStore::clearSlot(uint8_t slot) {
  if (!mounted_ || slot >= MAX_LAYOUT_SLOTS) return false;
  char path[32];
  slotPath(slot, path, sizeof(path));
  if (LittleFS.exists(path)) LittleFS.remove(path);
  memset(&meta_[slot], 0, sizeof(SlotMeta));
  LittleFS.remove(sourcePath(slot));
  return saveCatalog();
}

uint8_t LayoutStore::firstUsedSlot() const {
  for (uint8_t i = 0; i < MAX_LAYOUT_SLOTS; ++i) {
    if (meta_[i].used) return i;
  }
  return 0;
}

uint8_t LayoutStore::nextUsedSlot(uint8_t current, int8_t dir) const {
  int step = (dir >= 0) ? 1 : -1;
  for (int i = 1; i <= MAX_LAYOUT_SLOTS; ++i) {
    int idx = (static_cast<int>(current) + step * i) % MAX_LAYOUT_SLOTS;
    if (idx < 0) idx += MAX_LAYOUT_SLOTS;
    if (meta_[idx].used) return static_cast<uint8_t>(idx);
  }
  return current;
}



bool LayoutStore::saveSource(uint8_t slot, const String& text) {
  if (!mounted_ || slot >= MAX_LAYOUT_SLOTS) return false;
  File f = LittleFS.open(sourcePath(slot), "w");
  if (!f) return false;
  const size_t written = f.print(text);
  f.close();
  return written == text.length();
}

String LayoutStore::loadSource(uint8_t slot) {
  if (!mounted_ || !LittleFS.exists(sourcePath(slot))) return String();
  File f = LittleFS.open(sourcePath(slot), "r");
  const String text = f.readString();
  f.close();
  return text;
}

} // namespace daktyl