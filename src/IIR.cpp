#include "IIR.h"
#include <algorithm>
#include <cmath>

IIR::IIR(float e) { this->e(e); }

void IIR::reset() { _first = true; }

void IIR::e(float v) { 
  _e = std::max(std::min(v, 1.F), 0.F); 
  reset();
}

float IIR::e() const { return _e; }

void IIR::assign(float v) {
  _y = v;
  _first = true;
}
  
float IIR::operator=(float x) { 
  _y = _first ? x : _y * _e  + x * (1 - _e); 

  _first = std::isnan(_y);

  return _y;
}

IIR::operator float() const { return _y; }
