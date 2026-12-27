#include "localnet.h"
#include "fixes.h"
#include "ota.h"

#include <ESPping.h>
#ifdef ESP8266
#include <ESP8266WiFi.h>
//#include <ESP8266Ping.h>
#include <ESP8266HTTPClient.h>
#include <ESP8266httpUpdate.h>
#include <WiFiClientSecureBearSSL.h>
#define LED 2
#endif
#ifdef ESP32
#include <WiFi.h>
#include <HTTPUpdate.h>
#define LED 13
#endif

localnet::localnet(const std::string& ssid, const std::string& pwd, const std::string& name, uint8_t pin, bool inverted): _ssid{ssid}, _pwd{pwd}, _name{name}, _pin{pin}, _uptime{0}, _blink{true}, _inverted{inverted} {}

void localnet::enable_ping(const std::string& host) {
  if (host.size() > 0 && WiFi.hostByName(host.c_str(), _ping_ip)) _dt_ping.start(3000000, AsyncDelay::MILLIS);
  else {
    _dt_ping.start(0, AsyncDelay::MILLIS);
    _ping_ip = IPAddress(0,0,0,0);
  }
}

#if 0
void localnet::enable_heartbeat(const std::string& url) {
  _hb_url = url;
  if (url.size() > 0) {
    _dt_hb.start(600000, AsyncDelay::MILLIS);
  } else _dt_hb.start(0, AsyncDelay::MILLIS);
}
#endif

void localnet::blink(bool v) {
  _blink = v;
}

void localnet::begin() {
  pinMode(_pin, OUTPUT);

  digitalWrite(_pin, _inverted ? HIGH : LOW);

  WiFi.hostname(_name.c_str());
  WiFi.begin(_ssid.c_str(), _pwd.c_str());
  while (WiFi.status() != WL_CONNECTED) delay(500);
  digitalWrite(_pin, HIGH);

  _dt_blink.start(1000, AsyncDelay::MILLIS);

#ifdef DEBUG
  Serial.println(F("WiFi connected"));
  Serial.println(F("IP address: "));
  Serial.println(WiFi.localIP());
#endif

  randomSeed(micros());
}

uint32_t localnet::uptime() {
  // updated from https://github.com/jozef/Arduino-UpTime
  uint16_t now = millis() / 1000;
  uint16_t _uptime_short = _uptime;

  while (_uptime_short != now) {
    _uptime_short++;
    _uptime++;
    if (_uptime > 0xFFFF0000) ota::reset();
  }

  return _uptime;
}

void localnet::loop() {
  if (_dt_ping.getDelay() != 0 && _dt_ping.isExpired()) {
    if (!Ping.ping(_ping_ip, 3)) {
      WiFi.disconnect(true);
      delay(100);
      WiFi.begin(_ssid.c_str(), _pwd.c_str());
#ifdef ESP32
      ESP.restart();
#endif
    }
    _dt_ping.restart();
  }
  
  if (WiFi.status() != WL_CONNECTED) {
    digitalWrite(_pin, _inverted ? LOW : HIGH);
  } else if (!_blink) {
    digitalWrite(_pin, _inverted ? HIGH : LOW);
  } else if (_dt_blink.isExpired()) {
    digitalWrite(_pin, _inverted ? LOW : HIGH);
    delay(50);
    digitalWrite(_pin, _inverted ? HIGH : LOW);
    _dt_blink.restart();
  }

#if 0
  if (_dt_hb.getDelay() != 0 && _dt_hb.isExpired()) {
    std::unique_ptr<BearSSL::WiFiClientSecure> client(new BearSSL::WiFiClientSecure);
    client->setInsecure();
    HTTPClient https;
    bool connected = https.begin(*client, _hb_url.c_str());
    if(connected) {
      https.setTimeout(5000);
      https.GET();
    }
    https.end();
  } 
#endif
}

bool localnet::update(const std::string& server) {
#ifdef ESP8266 
  WiFiClient client;
  return ESPhttpUpdate.update(client, (server + "/" + _name + ".bin").c_str()) == HTTP_UPDATE_OK;
#endif
#ifdef ESP32
  WiFiClient client;
  return httpUpdate.update(client, (server + "/" + _name + ".bin").c_str()) == HTTP_UPDATE_OK;
#endif
}

std::string localnet::status () {
  std::string s;
/*  s += "SDK version: " + std::to_string(ESP.getSdkVersion()) + "\n";
  s += "Core Version: " + std::to_string(ESP.getCoreVersion()) + "\n";
  s += "Boot Version: " + std::to_string(ESP.getBootVersion()) + "\n";
  s += "Boot Mode: " + std::to_string(ESP.getBootMode()) + "\n";
  s += "CPU Frequency: " + std::to_string(ESP.getCpuFreqMHz()) + " MHz\n";
*/
#ifdef ESP8266
  s += "Reset reason: " + std::to_string(ESP.getResetReason()) + " - ";
#endif
  s += "WiFi signal strenght: " + std::to_string(WiFi.RSSI()) + " dBm - ";
  s += "Uptime: " + std::to_string(uptime()) + " s - ";
  s += "IP: " + std::to_string(WiFi.localIP().toString());
  return s;
}
