#include "timer.h"
#include "fixes.h"


bool timer::event (uint8_t id, const entry& e) {
  if (id < 1 || id > TIMER_EVENTS || e.minute > 1439 || e.channel > 7) return false;
  _events[id - 1] = e;
  return true;
}

bool timer::day (uint8_t wday, uint16_t events) {
  if (wday > 6 || events >> TIMER_EVENTS) return false;
  _days[wday] = events;
  return true;
}

void timer::check (localtime::tm* tm) {
  if (tm->Year < 50) return;   // no time from NTP yet

  uint16_t mod = uint16_t(tm->Hour) * 60 + tm->Minute;
  uint32_t mow = uint32_t(tm->Wday) * 1440 + mod;
  if (mow == _last_mow) return;
  _last_mow = mow;

  for (uint8_t i = 0; i < TIMER_EVENTS; i++) {   // in order: in the same minute the highest id wins
    const entry& e = _events[i];
    if (!e.enabled || !((_days[tm->Wday] >> i) & 1) || e.minute != mod) continue;
    if (_action) _action(e.channel, e.on);
  }
}

std::string timer::programs() const {
  std::string m;
  for (uint8_t i = 0; i < TIMER_EVENTS; i++) {
    const entry& e = _events[i];
    if (!e.minute && !e.enabled && !e.on && !e.channel) continue;   // never defined
    m += std::to_string(i + 1) + ": " + to_string_padded(e.minute / 60) + ":" + to_string_padded(e.minute % 60) +
      (e.on ? " on" : " off");
    if (e.channel) m += " " + std::to_string(int(e.channel));
    if (!e.enabled) m += " (disabled)";
    m += "\n";
  }
  const char* names[] = { "sun", "mon", "tue", "wed", "thu", "fri", "sat" };
  for (uint8_t d = 0; d < 7; d++) {
    std::string l;
    for (uint8_t i = 0; i < TIMER_EVENTS; i++) if ((_days[d] >> i) & 1) l += (l.size() ? "," : "") + std::to_string(i + 1);
    m += std::string(names[d]) + ": " + (l.size() ? l : "0") + "\n";
  }
  return m;
}
