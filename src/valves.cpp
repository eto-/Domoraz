#include "valves.h"
#include "fixes.h"

valves::valves (const uint8_t* pins, uint8_t n_pins): _n_ports(std::min(n_pins, uint8_t(MAX_PORTS))) {
  for (uint8_t i = 0; i < _n_ports; i++) _ports[i].pin = pins[i];

  _disabled = false;
  _program_group = -1;

  wipe();
}
    
void valves::program_week (uint8_t port, int8_t program_group, uint8_t hm[2], uint8_t delay_m, uint8_t duration_m, uint8_t modulo) {
  auto fix_time = [](uint8_t h, uint16_t m) {
    h = (h + m / 60) % 24;
    m %= 60;
    return std::pair<uint8_t, uint8_t>{h, m};
  };

  for (uint8_t i = 0; i < 7; i++) {
    if (modulo > 1 && i % modulo) continue;
    std::pair<uint8_t, uint8_t> start_hm = fix_time(hm[0], uint16_t(hm[1]) + delay_m);
    std::pair<uint8_t, uint8_t> stop_hm = fix_time(hm[0], uint16_t(hm[1]) + delay_m + duration_m);
    
    entry e{port, true, false, program_group, i, start_hm.first, start_hm.second, stop_hm.first, stop_hm.second};
    program(e);
  }
}

void valves::wipe () {
  _n_programs = 0;

  for (uint16_t i = 0; i < MAX_PROGRAMS; i++) _programs[i].running = _programs[i].enabled = 0;
}

void valves::program(entry& e) { 
  if (_n_programs < MAX_PROGRAMS) _programs[_n_programs++] = e; 
}

void valves::begin() {
  for (uint8_t i = 0; i < _n_ports; i++) {
    pinMode(_ports[i].pin, OUTPUT);
    digitalWrite(_ports[i].pin, 0);
  }
}

bool valves::_check_t (localtime::tm* tm, int i) {
  if (_programs[i].enabled == 0) return false;
  if (_program_group >= 0 && _programs[i].program_group != _program_group) return false;

  uint16_t mow_now = (uint16_t(tm->Wday) * 24 + tm->Hour) * 60 + tm->Minute;
  uint16_t mow_start = (uint16_t(_programs[i].wday) * 24 + _programs[i].start_h) * 60 + _programs[i].start_m;
  uint16_t mow_stop = (uint16_t(_programs[i].wday) * 24 + _programs[i].stop_h) * 60 + _programs[i].stop_m;

  if (mow_start < mow_stop) {
    if (mow_now >= mow_start && mow_now < mow_stop) return true;
  } else {
    if (mow_now >= mow_start || mow_now < mow_stop) return true;
  }
  return false;
}

void valves::schedule (localtime::tm* tm) {
  for (uint8_t i = 0; i < _n_ports; i++) {
    if (_ports[i].forced) _ports[i].forced--; // schedule is called every minute
    _ports[i].running = _ports[i].forced;
  }
    
  for (int i = 0; i < _n_programs; i++) 
    if (_check_t(tm, i)) {
      _programs[i].running = true;
      if (_ports[_programs[i].port].enabled) _ports[_programs[i].port].running = true;
    } else _programs[i].running = false;
  
  for (uint8_t i = 0; i < _n_ports && !_disabled; i++) digitalWrite(_ports[i].pin, _ports[i].running);
}

void valves::disable (bool b) {
  _disabled = b;
  for (uint8_t i = 0; i < _n_ports && _disabled; i++) digitalWrite(_ports[i].pin, 0);
}

void valves::force(uint8_t port_id, bool b) {
  if (port_id < _n_ports) _ports[port_id].forced = b ? MAX_FORCE_MINUTES + 1 : 0; // + 1 as schedule decrements before opening
}

void valves::enable(uint8_t port_id, bool b) {
  if (port_id < _n_ports) _ports[port_id].enabled = b;
}

std::string valves::program_dsc(int8_t id) const {
  if (id < 0 || id >= _n_programs) return "-";

  const entry &e = _programs[id];
  std::string m = "ID=" + std::to_string(int(id)) + " Port=" + std::to_string(e.port) + " En=" + std::to_string(e.enabled);
  m += " Run=" + std::to_string(e.running) + " Gr=" + std::to_string(int(e.program_group)) +  " Day=" + std::to_string(e.wday);
  m += " Start=" + std::to_string(e.start_h) + ":" + to_string_padded(e.start_m);
  m += " End=" + std::to_string(e.stop_h) + ":" + to_string_padded(e.stop_m);

  return m;
}

std::string valves::_port_dsc(int8_t id) const {
  if (id < 0 || id >= _n_ports) return "-";

  const port &e = _ports[id];
  std::string m = "Port=" + std::to_string(id) + " Pin=" + std::to_string(e.pin);
  m += " En=" + std::to_string(e.enabled) + " Force=" + std::to_string(bool(e.forced)) + " Run=" + std::to_string(e.running);

  return m;
}

std::string valves::status() const {
  std::string m = "Valves\n";
  m += "Disable: " + std::to_string(_disabled) + "\nPorts: " + std::to_string(_n_ports) + "\n";
  for (int i = 0; i < _n_ports; i++) m += _port_dsc(i) + "\n";
  m += "Program Group: " + std::to_string(int(_program_group)) + "\n";
  m += "Programs: " + std::to_string(_n_programs) + " of " + std::to_string(MAX_PROGRAMS) + "\n";
  //for (int i = 0; i < _n_programs; i++) m += program_dsc(i) + "\n";
  return m;
}
std::string valves::dump() const {
  std::string m = "Programs\n";
  for (int i = 0; i < _n_programs; i++) if (_programs[i].running) m += program_dsc(i) + "\n";
  return m;
}

std::string valves::active_programs() const {
  std::string m = "Valve programs\n";
  for (int i = 0; i < _n_programs; i++) if (_programs[i].running) m += program_dsc(i) + "\n";
  return m;
}
