#pragma once
#include <stdint.h>

#include <string>

// Hora de pared sin RTC: la PC (agente o web) manda el epoch en hora local y la placa lo sigue con millis().
struct CivilTime {
  int year, month, day;  // month 1..12
  int weekday;           // 0 = domingo
  int hour, minute, second;
};

CivilTime civilFromEpoch(uint32_t epoch);

class WallClock {
 public:
  void set(uint32_t epoch, uint32_t nowMs);
  bool valid() const { return valid_; }
  uint32_t epochAt(uint32_t nowMs) const;

 private:
  bool valid_ = false;
  uint32_t epoch_ = 0, setMs_ = 0;
};

std::string formatTime(const CivilTime& t, bool h12, bool seconds);  // "09:05", "9:05 pm"
std::string formatDate(const CivilTime& t);                          // "mar 2 dic"
