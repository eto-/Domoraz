#ifndef SENSOR_METHANE_H
#define SENSOR_METHANE_H
#include "sensor.h"

class methane_sensor: public sensor {
  public:
    methane_sensor(const char* n, uint16_t refresh);
    virtual ~methane_sensor () {}

    void alarm(float threshold);
    
    virtual void begin ();
    virtual void loop ();
  private:
    uint8_t _pin, _bzr;
    float _thr;
    AsyncDelay _bzr_dt;
};

#endif
