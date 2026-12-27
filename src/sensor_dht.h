#ifndef SENSOR_DHT_H
#define SENSOR_DHT_H
#include "sensor.h"
#include <DHT.h>

class DHT_sensor: public sensor {
  public:
    DHT_sensor(const char* n, uint16_t refresh, uint8_t pin, int sensor_type);
    virtual ~DHT_sensor () {}
    
    virtual void begin ();
    virtual void loop ();
  private:
    DHT _dht;
};

#endif
