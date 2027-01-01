#include "thermostat.h"
#include "fixes.h"

thermostat::thermostat (uint8_t pin_on, uint8_t pin_off, uint8_t pin_led): _pin_on(pin_on), _pin_off(pin_off), _pin_led(pin_led) {
  for (uint16_t i = 0; i < MAX_PROGRAMS; i++) _programs[i].wdays = 0;
  _hysteresis = 0.5;
  _min = 6;
  _program_id = _next_id = -1;
  _forced = _disabled = _on = _started = false;
  _program_group = -1;
  _set_on(false);
}

bool thermostat::program (uint8_t id, const entry& e) {
  if (id >= MAX_PROGRAMS) return false;
  if (e.wdays && e.start_h * 60 + e.start_m >= e.stop_h * 60 + e.stop_m) return false;
  _programs[id] = e;
  return true;
}

void thermostat::begin() {
  pinMode(_pin_on, OUTPUT);
  if (_pin_on != _pin_off) pinMode(_pin_off, OUTPUT);
  pinMode(_pin_led, OUTPUT);

  _dt.start(10000, AsyncDelay::MILLIS);
  _strobe = true;
}

void thermostat::set_t (float t, localtime::tm* tm) {
  _program_id = -1;
  _next_id = -1;
  
  uint16_t mow_now = (uint16_t(tm->Wday) * 24 + tm->Hour) * 60 + tm->Minute;
  uint16_t dt_next = -1;

  for (int8_t i = 0; i < MAX_PROGRAMS; ++i) {
    if (_program_group >= 0 && !(((_programs[i].program_groups << 1) >> _program_group) & 1)) continue;

    for (uint8_t d = 0; d < 7; ++d) {
      if (!((_programs[i].wdays >> d) & 1)) continue;

      uint16_t mow_start = (uint16_t(d) * 24 + _programs[i].start_h) * 60 + _programs[i].start_m;
      uint16_t mow_stop = (uint16_t(d) * 24 + _programs[i].stop_h) * 60 + _programs[i].stop_m;

      if (mow_now >= mow_start && mow_now < mow_stop) _program_id = i;

      uint16_t dt = (10080 + mow_start - mow_now) % 10080;
      if (dt < dt_next) {
        _next_id = i;
        dt_next = dt;
      }
    }
  }

  if (_program_id >= 0) _started = false;
  else _stopped = false;
  
  _stopped = (_program_id < 0) ? 0 : _stopped;
      
  _set_on(t < _min ||
      (!_stopped && _program_id >= 0 && t < _programs[_program_id].t + _hysteresis * _on) || 
      (_started && _next_id >= 0 && t < _programs[_next_id].t + _hysteresis * _on));
}

void thermostat::force (bool b) {
  _forced = b;
  _set_on(_on);
  
  _started = false;
  _stopped = false;
}

void thermostat::disable (bool b) {
  _disabled = b;
  _set_on(_on);

  _started = false;
  _stopped = false;
}

void thermostat::start (bool b) {
  _started = b;
  _stopped = b ? false : _stopped;
}

void thermostat::stop (bool b) {
  _stopped = b;
  _started = b ? false : _started;
}

void thermostat::hysteresis (float v) {
  _hysteresis = v;
}

void thermostat::program_group (int8_t i) {
  _program_group = i;
}

void thermostat::_set_on (bool on) {
  on |= _forced;
  on &= !_disabled;
  
  if (on == _on) return;
  
  _strobe = true;
  _on = on;
}

void thermostat::loop() {
  digitalWrite(_pin_led, _on ? LOW : HIGH);

  if (_pin_on != _pin_off ) {
    if (_strobe) {
      digitalWrite(_on ? _pin_on : _pin_off, HIGH);
      digitalWrite(_on ? _pin_off : _pin_on, LOW);
      _strobe = false;
      delay(50);
    } 
    if (_dt.isExpired()) {
      _strobe = true;
      _dt.restart();
    }

    digitalWrite(_pin_on, LOW);
    digitalWrite(_pin_off, LOW);
  } else digitalWrite(_pin_on, _on ? HIGH : LOW);
}

std::string thermostat::_program_dsc(int8_t id) const {
  if (id < 0 || id >= MAX_PROGRAMS || !_programs[id].wdays) return "-";

  const entry &e = _programs[id];
  std::string m = "ID=" + std::to_string(int(id)) + " T=" + std::to_string(e.t) + "C";
  m += " Gr=";
  for (uint8_t g = 0; g < 8; g++) if ((e.program_groups >> g) & 1) m += std::to_string(int(g + 1));
  m += " Day=";
  for (uint8_t d = 0; d < 7; d++) if ((e.wdays >> d) & 1) m += std::to_string(int(d));
  m += " Start=" + std::to_string(e.start_h) + ":" + to_string_padded(e.start_m);
  m += " End=" + std::to_string(e.stop_h) + ":" + to_string_padded(e.stop_m);
  
  return m;
}

std::string thermostat::status() {
  std::string m = "Thermostat\n";
  m += "Heating: " + std::to_string(_on) + "\nForce: " + std::to_string(_forced) + "\nDisable: " + std::to_string(_disabled) + "\n";
  m += "Start: " + std::to_string(_started) + "\nHysteresys: " + std::to_string(_hysteresis) + "\n";
  m += "Program Group: " + std::to_string(int(_program_group)) + "\n";
  m += "Min: " + std::to_string(_min) + "C\n";
  m += "Program ID: " + std::to_string(_program_id) + "\nPrograms: up to " + std::to_string(MAX_PROGRAMS) + "\n";
  for (int i = 0; i < MAX_PROGRAMS; i++) if (_programs[i].wdays) m += _program_dsc(i) + "\n";
  return m + "\n\n";
}
