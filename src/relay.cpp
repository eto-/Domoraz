#include "relay.h"
#ifdef ESP32
#include <driver/gpio.h>
#endif
#include "fixes.h"


relay::relay(const char* name, uint16_t refresh, uint8_t pin): sensor(name, refresh), _pin{pin} {
}

void relay::begin () {
#ifdef ESP32
  gpio_hold_dis(gpio_num_t(_pin));   // released, in case the previous firmware held it through the restart
#endif
  pinMode(_pin, OUTPUT);
  digitalWrite(_pin, _on);

  _m.resize(1);
  _m[0].property = "On";
  _m[0].unit = "";

  _dt.restart();
}

void relay::loop () {
  if (_dt.isExpired()) {
    _m[0].value.assign(_on);
    _m[0].updated = true;
    _dt.repeat();
  }
}

void relay::on(bool b) {
  _on = b;
  digitalWrite(_pin, _on);
}
