#include "mqtt.h"
#include "fixes.h"

namespace {
  mqtt *m_ = 0;
  void callback_(const char* topic, byte* payload, unsigned int length) {
    if (m_) m_->callback(topic, payload, length);
  }
}

mqtt::mqtt(const char* broker, const char* name, const char* user, const char* pwd, const char* domain): _t{broker, 1883, callback_, _w}, _user{user}, _pwd{pwd}, _n_cbs{0} {

  _name = (domain ? std::string(domain) : _user) + "/" + name;

  m_ = this;

  _t.setBufferSize(4095);
}

void mqtt::begin() {
  _dt.start(0, AsyncDelay::MILLIS);
  loop();
}


void mqtt::loop() {
  if (!_t.connected()) {
    if (_dt.isExpired()) {
      if (_t.connect(_name.c_str(), _user.size() ? _user.c_str() : 0, _pwd.size() ? _pwd.c_str() : 0)) {
#ifdef DEBUG
        Serial.println("MQTT connected");
#endif
        publish("mqtt/connected", 1);
        _t.subscribe((_name + "/cmd/#").c_str());
      } else {
#ifdef DEBUG
        Serial.print("MQTT failed, rc=");
        Serial.println(_t.state());
#endif
        _dt.start(10000, AsyncDelay::MILLIS);
      }
    }
  } else _t.loop();
}

void mqtt::ping(uint32_t uptime) {
  publish("mqtt/ping", std::to_string(uptime));
}

void mqtt::callback(const std::string& topic, byte* payload, unsigned int length) {
  std::string t(topic);
  std::string p((char*)payload, length);

#ifdef DEBUG
  Serial.print("Message arrived [");
  Serial.print(t.c_str());
  Serial.print("] ");
  Serial.println(p.c_str());
#endif

  for (int i = 0; i < _n_cbs; i++)
    if (_cbs[i].w == t) return _cbs[i].cb(p.c_str());

   publish("mqtt/unknown", t.c_str());
}

void mqtt::publish(const std::string& topic, bool b) {
  publish(topic, b ? "1" : "0");
}

void mqtt::publish(const std::string& topic, int v) {
  publish(topic, std::to_string(v));
}

void mqtt::publish(const std::string& topic, float v) {
  publish(topic, std::to_string(v));
}

void mqtt::publish(const std::string& topic, const char* p) {
  publish(topic, std::string(p));
}

void mqtt::publish(const std::string& topic, const std::string& payload) {
  bool b = _t.publish((_name + "/" + topic).c_str(), payload.c_str());
#ifdef DEBUG
  if (!b) {
    Serial.print("MQTT publish ");
    Serial.println(_t.state());
  }
  Serial.print(topic.c_str());
  Serial.print(" ");
  Serial.println(payload.c_str());
#endif

}

void mqtt::subscribe(const std::string& topic, callback_t callback) {
  if (_n_cbs >= MAX_CB) return;
  _cbs[_n_cbs].w = _name + "/" + topic;
  _cbs[_n_cbs].cb = callback;
  _n_cbs++;
}

std::string mqtt::status() {
  return "MQTT: " + std::to_string(_n_cbs) + " callbacks registered";
}
