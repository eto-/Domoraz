#ifndef LOCALTIME_H
#define LOCALTIME_H
#include <string>
#include <TimeLib.h>
#include <Timezone.h>
#include <WiFiUdp.h>
#include <NTPClient.h>
#include <AsyncDelay.h>

class localtime {
  public:
    localtime();
    void begin();
    void loop();

    time_t utc() { return ::now(); }
    time_t now() { return _tz.toLocal(utc()); }

    typedef tmElements_t tm;

    tm* time(time_t t=0);
    
    std::string str();
    
    std::string status();
  private:
    Timezone _tz;
    WiFiUDP _udp;
    NTPClient _ntp;
    bool _valid;

    tm _tm;
    
    AsyncDelay _dt;
};

#endif
