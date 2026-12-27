#include "ota.h"
#include <ArduinoOTA.h>
#include "fixes.h"

ota::ota(const char* name, const char* pwd) {
  ArduinoOTA.setHostname(name);
  ArduinoOTA.setPassword(pwd);
}

void ota::begin() {
  ArduinoOTA.begin();
}

void ota::loop() {
  ArduinoOTA.handle();
}

void ota::reset() {
#ifdef ESP8266 
  ESP.reset();
#endif
#ifdef ESP32
  ESP.restart();
#endif
}
