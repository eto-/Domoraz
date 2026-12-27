#ifndef SENSOR_DS1W_H
#define SENSOR_DS1W_H
#include "sensor.h"
#include <array>

#ifndef MAX_SENSORS 
#define MAX_SENSORS 10
#endif

class DS1W_bus;

class DS1W_sensor: public sensor {
  public:
    typedef std::array<uint8_t, 8> serial_t;
    static String serial2str (serial_t d);

    DS1W_sensor(const char* n, uint16_t refresh, uint8_t pin): DS1W_sensor(n, refresh, pin, serial_t{0}) {}
    DS1W_sensor(const char* n, uint16_t refresh, uint8_t pin, serial_t ser);
    virtual ~DS1W_sensor () {}

    virtual void begin ();
    virtual void loop ();

    std::string ids();

  private:
    static DS1W_bus *_bus;
    static int8_t _first;

    int8_t _id;
    serial_t _s;
};


#endif
