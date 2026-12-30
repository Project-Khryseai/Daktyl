#pragma once
#include <stdint.h>
#include <stddef.h>
#include <LayoutFormat.h>
#include <Arduino.h>

namespace daktyl {

static constexpr uint8_t MAX_LAYOUT_SLOTS = 32;

struct SlotMeta {
  char name[20];
  uint8_t rgb[3];
  bool used;
};

class LayoutStore {
public:
  bool begin();

  bool saveSlot(uint8_t slot, const Layout& layout, const char* name, const uint8_t rgb[3]);
  bool loadSlot(uint8_t slot, Layout& out);
  bool clearSlot(uint8_t slot);

  const SlotMeta& getMeta(uint8_t slot) const {
    return meta_[slot < MAX_LAYOUT_SLOTS ? slot : 0];
  }
  bool isUsed(uint8_t slot) const {
    return slot < MAX_LAYOUT_SLOTS && meta_[slot].used;
  }
  uint8_t firstUsedSlot() const;
  uint8_t nextUsedSlot(uint8_t current, int8_t dir) const;

  // Backward-compatible wrappers (slot 0)
  bool save(const Layout& layout) {
    return saveSlot(0, layout, meta_[0].name, meta_[0].rgb);
  }
  bool load(Layout& out) {
    return loadSlot(0, out);
  }
  bool clear() {
    return clearSlot(0);
  }

  bool saveSource(uint8_t slot, const String& text);
  String loadSource(uint8_t slot);

private:
  bool saveCatalog();
  bool loadCatalog();
  static void slotPath(uint8_t slot, char* buf, size_t len);

  SlotMeta meta_[MAX_LAYOUT_SLOTS] = {};
  bool mounted_ = false;
};

}  // namespace daktyl