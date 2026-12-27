#include "sensor_hih.h"
#include "fixes.h"


HIH61xx_sensor::HIH61xx_sensor(const char* name, uint16_t refresh): sensor(name, refresh), _hih(Wire) {
}

void HIH61xx_sensor::begin () { 
  Wire.begin ();
  _hih.initialise();
  
  _m.resize(2);
  _m[0].property = "T";
  _m[1].property = "RH";
  _m[0].unit = " °C";
  _m[1].unit = " %";
  _hih.start();

  _dt.expire();
}


void HIH61xx_sensor::loop () {
  if (_dt.isExpired() && !_hih.isSampling()) {
    _hih.start();
    _dt.repeat();
    _waiting = true;
  }
  
  _hih.process();
  
  if (_waiting && _hih.isFinished()) {
    _m[0].value = _hih.getAmbientTemp() / 100.F;
    _m[1].value = _hih.getRelHumidity() / 100.F;
    _m[0].updated = _m[1].updated = true;

    _waiting = false;
  }
}
