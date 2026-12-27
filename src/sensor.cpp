#include "sensor.h"
#include <utility>
#include "fixes.h"


sensor::sensor (const char* name, uint16_t refresh): _dt{refresh, AsyncDelay::MILLIS}, _name{name} {}

float sensor::value(uint8_t id) const { return _m[id].value; }
float sensor::IIR(uint8_t id) const { return (_m.size() > id) ? _m[id].value.e() : -1; }

std::list<std::pair<const std::string, const std::string>> sensor::publish() {
  std::list<std::pair<const std::string, const std::string>> r;
  for (measure &x : _m) { 
    if (x.updated) r.push_back(std::make_pair("sensor/" + _name + "/" + x.property, std::string(::String(float(x.value), (unsigned int) x.digits).c_str())));
    x.updated = false;
  }
  return r;
}

void sensor::IIR (float e) {
  for (measure &x : _m) x.value.e(e);
}

