#include <Preferences.h>
#include "Storage.h"

namespace storage {

static constexpr const char* NVS_NAMESPACE = "daktyl";
static constexpr const char* NVS_KEY_CAL = "cal_v1";

bool loadCalibration(CalData& out) {
  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, true)) return false;

  // Missing key returns 0
  if (prefs.getBytesLength(NVS_KEY_CAL) != sizeof(CalData)) {
    prefs.end();
    return false;
  }

  const size_t read_len = prefs.getBytes(NVS_KEY_CAL, &out, sizeof(CalData));
  prefs.end();

  if (read_len != sizeof(CalData)) return false;

  return out.state_mv[LADDER_STATE_COUNT - 1] > out.state_mv[0];
}

bool saveCalibration(const CalData& data) {
  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, false)) return false;

  const size_t written = prefs.putBytes(NVS_KEY_CAL, &data, sizeof(CalData));
  prefs.end();

  return written == sizeof(CalData);
}

void clearCalibration() {
  Preferences prefs;
  if (!prefs.begin(NVS_NAMESPACE, false)) return;

  prefs.remove(NVS_KEY_CAL);
  prefs.end();
}

}