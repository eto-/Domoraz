#ifndef SENSOR_SCD4X_H
#define SENSOR_SCD4X_H
#include "sensor.h"
#include <SparkFun_SCD4x_Arduino_Library.h>

class SCD4X_sensor: public sensor {
  public:
    SCD4X_sensor(const char* n, uint16_t refresh);
    virtual ~SCD4X_sensor () {}
    
    virtual void begin ();
    virtual void loop ();
  private:
    SCD4x _scd4x;
};

#endif
