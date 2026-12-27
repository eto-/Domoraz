#include "localtime.h"
#include "fixes.h"

TimeChangeRule CEST = {"CEST", Last, Sun, Mar, 2, 120};
TimeChangeRule CET = {"CET ", Last, Sun, Oct, 3, 60};

localtime::localtime(): _tz(CET, CEST), _ntp(_udp), _valid(false) {}

void localtime::begin() {
  _ntp.begin();
  _dt.start(600000, AsyncDelay::MILLIS);
  loop();
}

localtime::tm* localtime::time(time_t t) {
  if (!t) t = now();
  ::breakTime (t, _tm);
  _tm.Wday--;

  return &_tm;
}

std::string localtime::str() {
  tm* t = this->time();
  
  std::string r = std::to_string(::dayShortStr(t->Wday + 1)) + " ";
  r += std::to_string(t->Day) + " ";
  r += std::to_string(::monthShortStr(t->Month)) + " ";
  r += to_string_padded(t->Hour) + ":" + to_string_padded(t->Minute) + ":" + to_string_padded(t->Second);

  return r;
}

void localtime::loop() {
  if (_dt.isExpired() || !_valid) {
#ifdef DEBUG
    Serial.println("Quering NTP");
#endif
    _ntp.update();
    time_t t = _ntp.getEpochTime();
    if (t > 1000) {
      setTime(t);
      _valid = true;
#ifdef DEBUG
      Serial.println("NTP acquired");
      Serial.println(str().c_str());
#endif
    }
    _dt.repeat();
  }
}

std::string localtime::status() {
  return "Localtime: " + str() + " - TimeT: " + std::to_string(utc());
}
