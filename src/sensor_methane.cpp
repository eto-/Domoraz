#include "sensor_methane.h"
#include "fixes.h"


methane_sensor::methane_sensor(const char* name, uint16_t refresh): sensor(name, refresh), _pin(A0), _bzr(13), _thr(-1), _bzr_dt{20000, AsyncDelay::MILLIS} {
}

void methane_sensor::alarm(float thr) {
  _thr = thr;
}

void methane_sensor::begin () { 
  pinMode(_pin, INPUT);
  pinMode(_bzr, OUTPUT);
#ifdef ESP8266
  analogWriteFreq(2000);   // ESP8266 only; on ESP32 the buzzer keeps the default frequency
#endif
  analogWrite(_bzr, 127);
  delay(100);
  analogWrite(_bzr, 0);

  _m.resize(2);
  _m[0].property = "Rs";
  _m[0].unit = "Ohm";
  _m[1].property = "Alarm";
  _m[1].unit = "Active";

  _bzr_dt.expire();
  _dt.repeat();  // wait for some stabilization
}


void methane_sensor::loop () {
  if (_dt.isExpired()) {
    for (int i = 0; i < 5; i++) {
      analogRead(_pin);
      delay(10);
    }

#define S2V (3.3 / 1023)
#define VC 5
#define RL 1000
#define RS(s) (((VC / (s * S2V)) - 1) * RL)
    _m[0].value = RS(analogRead(_pin));
    _m[0].updated = true;
    _m[1].value.assign(_bzr_dt.isExpired() ? 0 : 1);
    _m[1].updated = true;
    _dt.repeat();

    if (_m[0].value < _thr) {
      analogWrite(_bzr, 127);
      _bzr_dt.restart();
    }

    if (_bzr_dt.isExpired()) analogWrite(_bzr, 0);
  }
}
