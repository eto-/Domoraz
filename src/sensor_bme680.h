#ifndef SENSOR_BME680_H
#define SENSOR_BME680_H
#include "sensor.h"
#include <Adafruit_BME680.h>

class BME680_sensor: public sensor {
  public:
    BME680_sensor(const char* n, uint16_t refresh);
    virtual ~BME680_sensor () {}
    
    virtual void begin ();
    virtual void loop ();
  private:
    Adafruit_BME680 _bme;
};

#endif
