#include "sensor_dht.h"
#include <AsyncDelay.h>
#include "fixes.h"

DHT_sensor::DHT_sensor(const char* n, uint16_t refresh, uint8_t pin, int type): sensor{n, refresh}, _dht(pin, type) {
}

void DHT_sensor::begin () { 
  _dht.begin();
  _dt.expire();
  
  _m.resize(2);
  _m[0].unit = " °C";
  _m[1].unit = " %";
  _m[0].property = "T";
  _m[1].property = "RH";
}

void DHT_sensor::loop () {
  if (_dt.isExpired()) {
    _m[0].value = _dht.readTemperature();
    _m[1].value = _dht.readHumidity();
    _m[0].updated = _m[1].updated = true;

    _dt.restart();
  }
}
