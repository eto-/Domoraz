#include "sensor_scd4x.h"
#include <AsyncDelay.h>
#include <Wire.h>
#include "fixes.h"

SCD4X_sensor::SCD4X_sensor(const char* n, uint16_t refresh): sensor{n, refresh}, _scd4x() {
}

void SCD4X_sensor::begin () { 
  Wire.begin ();
  Serial.print("Begin "); 
  Serial.println(_scd4x.begin());
  Serial.print("Stop "); 
  Serial.println(_scd4x.stopPeriodicMeasurement());
  Serial.print("Altitude "); 
  Serial.println(_scd4x.setSensorAltitude(680));
  Serial.print("Start "); 
  Serial.println(_scd4x.startPeriodicMeasurement());

  _dt.expire();
  
  _m.resize(3);
  _m[0].unit = " °C";
  _m[1].unit = " %";
  _m[2].unit = " ppm";
  _m[0].property = "T";
  _m[1].property = "RH";
  _m[2].property = "CO2";
}

void SCD4X_sensor::loop () {
  if (_dt.isExpired() && _scd4x.readMeasurement()) {
    _m[0].value = _scd4x.getTemperature();
    _m[1].value = _scd4x.getHumidity();
    _m[2].value = _scd4x.getCO2();
    _m[0].updated = _m[1].updated = _m[2].updated = true;

    _dt.restart();
  }
}
