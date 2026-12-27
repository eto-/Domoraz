#ifdef ESP32
#include "s60.h"
#include "fixes.h"


S60_plug::S60_plug(const char* name, uint8_t relay_pin, uint8_t button_pin, uint8_t rx_pin): _meter(name, 1000, rx_pin), _relay(name, 1000, relay_pin), _button{button_pin} {
}

void S60_plug::begin (bool on) {
  pinMode(_button, INPUT_PULLUP);
  _relay.on(on);
}

void S60_plug::loop () {
  bool pressed = digitalRead(_button) == LOW;
  if (pressed != _pressed && millis() - _pressed_ms > 50) {
    _pressed = pressed;
    _pressed_ms = millis();
    if (_pressed) on(!_relay.on());
  }

  if (_meter.alarm() && _relay.on()) _set(false);
}

void S60_plug::on(bool b) {
  if (b) _meter.reset_alarm();
  _set(b);
}

void S60_plug::scheduled(bool b) {
  if (b && _meter.alarm()) return;
  _set(b);
}

bool S60_plug::changed() {
  bool c = _changed;
  _changed = false;
  return c;
}

void S60_plug::_set (bool b) {
  if (b == _relay.on()) return;
  _relay.on(b);
  _meter.reset_values();
  _changed = true;
}

std::string S60_plug::status() const {
  return std::string("relay ") + (_relay.on() ? "on" : "off") + ", alarm " + (_meter.alarm() ? "active" : "off") + "\n" + _meter.status();
}

#endif
