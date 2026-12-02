#include "clock.h"

#include <stdio.h>

CivilTime civilFromEpoch(uint32_t epoch) {
  CivilTime t{};
  const uint32_t days = epoch / 86400u, secs = epoch % 86400u;
  t.hour = int(secs / 3600u);
  t.minute = int(secs / 60u % 60u);
  t.second = int(secs % 60u);
  t.weekday = int((days + 4u) % 7u);  // 1970-01-01 fue jueves
  // Días civiles (Howard Hinnant, "chrono-compatible low-level date algorithms").
  const int32_t z = int32_t(days) + 719468;
  const int32_t era = z / 146097;
  const uint32_t doe = uint32_t(z - era * 146097);
  const uint32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
  const uint32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
  const uint32_t mp = (5 * doy + 2) / 153;
  t.day = int(doy - (153 * mp + 2) / 5 + 1);
  t.month = int(mp < 10 ? mp + 3 : mp - 9);
  t.year = int(yoe) + era * 400 + (t.month <= 2 ? 1 : 0);
  return t;
}

void WallClock::set(uint32_t epoch, uint32_t nowMs) {
  epoch_ = epoch;
  setMs_ = nowMs;
  valid_ = true;
}

// La resta sin signo sigue funcionando cuando millis() da la vuelta (cada ~49 días).
uint32_t WallClock::epochAt(uint32_t nowMs) const { return valid_ ? epoch_ + (nowMs - setMs_) / 1000u : 0; }

std::string formatTime(const CivilTime& t, bool h12, bool seconds) {
  char buf[16];
  if (!h12) {
    if (seconds) snprintf(buf, sizeof(buf), "%02d:%02d:%02d", t.hour, t.minute, t.second);
    else snprintf(buf, sizeof(buf), "%02d:%02d", t.hour, t.minute);
    return buf;
  }
  const int h = t.hour % 12 == 0 ? 12 : t.hour % 12;
  const char* suffix = t.hour < 12 ? "am" : "pm";
  if (seconds) snprintf(buf, sizeof(buf), "%d:%02d:%02d %s", h, t.minute, t.second, suffix);
  else snprintf(buf, sizeof(buf), "%d:%02d %s", h, t.minute, suffix);
  return buf;
}

std::string formatDate(const CivilTime& t) {
  static const char* const kDays[] = {"dom", "lun", "mar", "mié", "jue", "vie", "sáb"};
  static const char* const kMonths[] = {"ene", "feb", "mar", "abr", "may", "jun",
                                        "jul", "ago", "sep", "oct", "nov", "dic"};
  if (t.month < 1 || t.month > 12 || t.weekday < 0 || t.weekday > 6) return "";
  return std::string(kDays[t.weekday]) + " " + std::to_string(t.day) + " " + kMonths[t.month - 1];
}
