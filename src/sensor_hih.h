#ifndef SENSOR_HIH_H
#define SENSOR_HIH_H
#include <Wire.h>
#include <HIH61xx.h>
#include "sensor.h"

class HIH61xx_bus;

class HIH61xx_sensor: public sensor {
  public:
    HIH61xx_sensor(const char* n, uint16_t refresh);
    virtual ~HIH61xx_sensor () {}
    
    virtual void begin ();
    virtual void loop ();
  private:
    HIH61xx<TwoWire> _hih;
    bool _waiting = false;
};

#endif
