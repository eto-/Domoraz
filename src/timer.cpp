#include "timer.h"
#include <cstdio>
#include "fixes.h"

#define T_MINUTE 0x07FF
#define T_ENABLED (1 << 11)
#define T_ON (1 << 12)
#define T_CHANNEL(w) (((w) >> 13) & 7)


void timer::begin (eeprom& e, uint8_t base) {
  _e = &e;
  _base = base;
  for (uint8_t i = 0; i < TIMER_EVENTS; i++) {
    _events[i] = e.get(base + i);
    if ((_events[i] & T_MINUTE) > 1439) _events[i] = 0;
  }
  for (uint8_t d = 0; d < 7; d++) _days[d] = e.get(base + TIMER_EVENTS + d) & ((1 << TIMER_EVENTS) - 1);
}

void timer::register_callback (mqtt& m) {
  m.subscribe("cmd/timer/program", [this, &m](const std::string& p) { m.publish("timer", program(p)); });
  m.subscribe("cmd/timer/enable", [this, &m](const std::string& p) { m.publish("timer", enable(p)); });
  m.subscribe("cmd/timer/day", [this, &m](const std::string& p) { m.publish("timer", day(p)); });
}

void timer::check (localtime::tm* tm) {
  if (tm->Year < 50) return;   // no time from NTP yet

  uint16_t mod = uint16_t(tm->Hour) * 60 + tm->Minute;
  uint32_t mow = uint32_t(tm->Wday) * 1440 + mod;
  if (mow == _last_mow) return;
  _last_mow = mow;

  for (uint8_t i = 0; i < TIMER_EVENTS; i++) {   // in order: in the same minute the highest id wins
    uint16_t w = _events[i];
    if (!(w & T_ENABLED) || !((_days[tm->Wday] >> i) & 1) || (w & T_MINUTE) != mod) continue;
    if (_action) _action(T_CHANNEL(w), w & T_ON);
  }
}

std::string timer::program(const std::string& p) {
  int id, h, mi, ch = 0;
  char a[4];
  if (sscanf(p.c_str(), "%d %d:%d %3s %d", &id, &h, &mi, a, &ch) < 4) return "malformed";
  std::string act(a);
  if (id < 1 || id > TIMER_EVENTS || h < 0 || h > 23 || mi < 0 || mi > 59 || ch < 0 || ch > 7 || (act != "on" && act != "off"))
    return "out of range";
  _events[id - 1] = (h * 60 + mi) | T_ENABLED | (act == "on" ? T_ON : 0) | (ch << 13);
  _save();
  return "ok";
}

std::string timer::enable(const std::string& p) {
  int id, b;
  if (sscanf(p.c_str(), "%d %d", &id, &b) != 2) return "malformed";
  if (id < 1 || id > TIMER_EVENTS || (b != 0 && b != 1)) return "out of range";
  if (b) _events[id - 1] |= T_ENABLED;
  else _events[id - 1] &= ~T_ENABLED;
  _save();
  return "ok";
}

std::string timer::day(const std::string& p) {
  int d, id;
  if (sscanf(p.c_str(), "%d %d", &d, &id) != 2) return "malformed";
  if (d < -1 || d > 6 || id < -TIMER_EVENTS || id > TIMER_EVENTS) return "out of range";
  for (int i = (d < 0) ? 0 : d; i <= ((d < 0) ? 6 : d); i++) {
    if (id == 0) _days[i] = 0;
    else if (id > 0) _days[i] |= 1 << (id - 1);
    else _days[i] &= ~(1 << (-id - 1));
  }
  _save();
  return "ok";
}

std::string timer::programs() const {
  std::string m;
  for (uint8_t i = 0; i < TIMER_EVENTS; i++) {
    uint16_t w = _events[i];
    if (!w) continue;   // never defined
    m += std::to_string(i + 1) + ": " + to_string_padded((w & T_MINUTE) / 60) + ":" + to_string_padded((w & T_MINUTE) % 60) +
      ((w & T_ON) ? " on" : " off");
    if (T_CHANNEL(w)) m += " " + std::to_string(T_CHANNEL(w));
    if (!(w & T_ENABLED)) m += " (disabled)";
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

void timer::_save () {
  if (!_e) return;
  for (uint8_t i = 0; i < TIMER_EVENTS; i++) _e->set(_base + i, _events[i]);
  for (uint8_t d = 0; d < 7; d++) _e->set(_base + TIMER_EVENTS + d, _days[d]);
  _e->sync();
}
