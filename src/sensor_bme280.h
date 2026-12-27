#ifndef SENSOR_BME280_H
#define SENSOR_BME280_H
#include "sensor.h"
#include <Adafruit_BME280.h>

class BME280_sensor: public sensor {
  public:
    BME280_sensor(const char* n, uint16_t refresh);
    virtual ~BME280_sensor () {}
    
    virtual void begin ();
    virtual void loop ();
  private:
    Adafruit_BME280 _bme;
};

#endif
