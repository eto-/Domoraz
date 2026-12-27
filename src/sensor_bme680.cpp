#include "sensor_bme680.h"
#include <AsyncDelay.h>
#include <Wire.h>
#include "fixes.h"

BME680_sensor::BME680_sensor(const char* n, uint16_t refresh): sensor{n, refresh}, _bme() {
}

void BME680_sensor::begin () { 
  Wire.begin();
  _bme.begin();
  _bme.setTemperatureOversampling(BME680_OS_8X);
  _bme.setHumidityOversampling(BME680_OS_2X);
  _bme.setPressureOversampling(BME680_OS_4X);
  _bme.setIIRFilterSize(BME680_FILTER_SIZE_3);
  _bme.setGasHeater(320, 150); // 320*C for 150 ms

  _dt.expire();
  
  _m.resize(4);
  _m[0].unit = " °C";
  _m[1].unit = " %";
  _m[2].unit = " mbar";
  _m[3].unit = " kohm";
  _m[0].property = "T";
  _m[1].property = "RH";
  _m[2].property = "P";
  _m[3].property = "R";

  _bme.beginReading();
}

void BME680_sensor::loop () {
  if (_dt.isExpired()) {
    if (_bme.remainingReadingMillis() == 0) {
      _bme.endReading();
      _m[0].value = _bme.temperature;
      _m[1].value = _bme.humidity;
      _m[2].value = _bme.pressure / 100.F;
      _m[3].value = _bme.gas_resistance / 1000.F;
   
      _m[0].updated = _m[1].updated = _m[2].updated = _m[3].updated = true;
   
      _dt.restart();
    }
    _bme.beginReading();
  }
}
