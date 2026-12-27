#ifndef SENSOR_H
#define SENSOR_H
#include <string>
#include <list>
#include <vector>
#include <AsyncDelay.h>
#include "IIR.h"

class sensor {
  public:
    sensor (const char* name, uint16_t refresh);
    virtual ~sensor () {}

    const std::string& name();
    virtual void begin () = 0;
    virtual void loop () = 0;

    void IIR (float e);
    float IIR (uint8_t id) const;

    void size() const;

    float value(uint8_t id) const;

    std::list<std::pair<const std::string, const std::string>> publish();

  protected:
    struct measure {
       class IIR value;
       std::string property, unit;
       bool updated;
       uint8_t digits = 1;   // decimals when published
    };

    std::vector<measure> _m;
    AsyncDelay _dt;

  private:
    const std::string _name;
};

#endif
