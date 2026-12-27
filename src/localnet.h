#ifndef LOCALNET_H
#define LOCALNET_H
#include <AsyncDelay.h>
#include <array>
#include <string>
#include "IPAddress.h"

class localnet {
  public:
    localnet(const std::string& ssid, const std::string& pwd, const std::string& name, uint8_t pin, bool inverted = true);
    void enable_ping(const std::string& host);
#if 0
    void enable_heartbeat(const std::string& url);
#endif

    void blink(bool);
    bool update(const std::string& server);

    void begin();
    void loop();

    uint32_t uptime();

    const std::string& name();
    std::string status();
  private:
    AsyncDelay _dt_ping, _dt_blink;
    std::string _ssid, _pwd, _name;
    uint8_t _pin;
    uint32_t _uptime;
    bool _blink, _inverted;
    IPAddress _ping_ip;
#if 0
    AsyncDelay _dt_hb;
    std::string _hb_url;
#endif
};

#endif
