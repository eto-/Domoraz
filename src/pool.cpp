#include "pool.h"
#include "fixes.h"


void pool::add (sensor *s) { _s.push_back(s); }
void pool::begin () { for (sensor *x : _s) x->begin(); }
void pool::loop () { for (sensor *x : _s) x->loop(); }
void pool::IIR (float v) { for (sensor *x : _s) x->IIR(v); }

std::list<std::pair<const std::string, const std::string>> pool::publish() {
  std::list<std::pair<const std::string, const std::string>> l;
  for (sensor *x : _s) l.splice(l.end(), x->publish());
  return l;
}

std::string pool::status() {
  return "Pool: " + std::to_string(_s.size()) + " sensors connected";
}
