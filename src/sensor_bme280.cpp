#include "sensor_bme280.h"
#include <Wire.h>
#include <AsyncDelay.h>
#include "fixes.h"

BME280_sensor::BME280_sensor(const char* n, uint16_t refresh): sensor{n, refresh}, _bme() {
}

void BME280_sensor::begin () { 
  Wire.begin();
  _bme.begin(0x76);
  _dt.expire();
  
  _m.resize(3);
  _m[0].unit = " °C";
  _m[1].unit = " %";
  _m[2].unit = " mbar";
  _m[0].property = "T";
  _m[1].property = "RH";
  _m[2].property = "P";
}

void BME280_sensor::loop () {
  if (_dt.isExpired()) {
    _m[0].value = _bme.readTemperature();
    _m[1].value = _bme.readHumidity();
    _m[2].value = _bme.readPressure() / 100.F;
    _m[0].updated = _m[1].updated = _m[2].updated = true;

    _dt.restart();
  }
}
