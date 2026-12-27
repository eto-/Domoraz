#ifndef POOL_H
#define POOL_H
#include <list>
#include <string>
#include "sensor.h"

class pool {
  public:
    void add (sensor *s);
    void begin ();
    void loop ();
    void IIR (float v);

    std::list<std::pair<const std::string, const std::string>> publish();

    std::string status();
  private:
    std::list<sensor *> _s;
};

#endif
