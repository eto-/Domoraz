#ifndef FIXES_H
#define FIXES_H
#include <string>

#ifdef ESP8266
#define TOSTRING_FIX
#define DEBUG
#endif

#ifdef ESP32
#define TOSTRING_FIX
#define DEBUG
#endif

#ifdef TOSTRING_FIX

namespace std {
  template<typename X> string to_string(const X& x) {
      return string(::String(x).c_str());
  }
  template<> inline string to_string<float>(const float& x) {
      return string(::String(x, 1).c_str());
  }
}

#endif

inline std::string to_string_padded(int v) { return (v > 9) ? std::to_string(v) : ("0" + std::to_string(v)); }


#endif
