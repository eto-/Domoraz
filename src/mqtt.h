#ifndef MQTT_H
#define MQTT_H
#include <PubSubClient.h>
#include <AsyncDelay.h>
#ifdef ESP8266
#include <ESP8266WiFi.h>
#endif
#ifdef ESP32
#include <WiFi.h>
#endif
#include <string>
#include <functional>

#ifndef MAX_CB
#define MAX_CB 50
#endif

class mqtt {
  public:
    mqtt(const char* broker, const char* name, const char* user = 0, const char* pwd = 0, const char* domain = 0);

    void ping(uint32_t uptime);
    void publish(const std::string& topic, bool b);
    void publish(const std::string& topic, int v);
    void publish(const std::string& topic, float v);
    void publish(const std::string& topic, const char* p);
    void publish(const std::string& topic, const std::string& payload);
    typedef std::function<void(const std::string&)> callback_t;
    void subscribe(const std::string& topic, callback_t callback);
    void callback(const std::string& topic, byte* payload, unsigned int length);

    void begin();
    void loop();

    std::string status();
  private:
    WiFiClient _w;
    PubSubClient _t;

    std::string _name, _user, _pwd;

    int8_t _n_cbs;
    struct entry {
      std::string w;
      callback_t cb;
    } _cbs[MAX_CB];

    AsyncDelay _dt;
};

#endif
