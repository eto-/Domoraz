#include <cmath>
#include "sensor_dht.h"
#include "sensor_methane.h"
#include "localtime.h"
#include "localnet.h"
#include "ota.h"
#include "mqtt.h"
#include "pool.h"
#include "fixes.h"
#include "keys.h"
#include "eeprom.h"
#include <AsyncDelay.h>

const char* name = "kitchen";
const char* router = ROUTER;

localnet n(WIFI_NAME, WIFI_PWD, name, 2); 
ota o(name, OTA_PWD);
class localtime t;

mqtt m(router, name, MQTT_BASE, MQTT_PWD);

pool p;

AsyncDelay dt_1m, dt_10m;

DHT_sensor s("env", 1000, D6, DHT22);
methane_sensor met("methane", 1000);

eeprom e;

void setup() {
#ifdef DEBUG
  Serial.begin(115200);
  delay(100);
#endif

  n.begin();
  n.enable_ping(router);
  o.begin();
  e.begin(0x1234, { 0 });

  t.begin();

  m.begin();
  m.subscribe("cmd/status", status);
  m.subscribe("cmd/refresh", refresh);
  m.subscribe("cmd/update", update);
  m.subscribe("cmd/threshold", threshold);
  m.subscribe("cmd/reset", [](const std::string&) { o.reset (); });

  p.add(&s);
  p.add(&met);
  p.begin();
  p.IIR(std::exp(-1/90.F)); // new readout accounts for 1%

  met.alarm(e.get(0));

  dt_1m.start(60000, AsyncDelay::MILLIS);
  dt_10m.start(600000, AsyncDelay::MILLIS);
}

void loop() {
  n.loop();
  o.loop();
  t.loop();

  m.loop();

  p.loop();

  if (dt_1m.isExpired()) {
    dt_1m.restart();
    for (auto const& x: p.publish()) m.publish(x.first, x.second);
    m.ping(n.uptime());
  }
  if (dt_10m.isExpired()) {
    dt_10m.restart();
  }
}

void status(const std::string& what) {
  if (what == "rev") m.publish("status", "Domoraz v0.3c"); 
  else if (what == "net") m.publish("status", n.status());
  else if (what == "ota") m.publish("status", "not implemented");
  else if (what == "time") m.publish("status", t.status()); 
  else if (what == "mqtt") m.publish("status", m.status());
  else if (what == "pool") m.publish("status", p.status());
  else if (what == "eeprom") m.publish("status", e.status());
  else m.publish("status", "unknown"); 
}

void refresh(const std::string&) {
  dt_10m.expire();
}

void update(const std::string& server) {
  if (n.update(server)) m.publish("update", "success");
  else m.publish("update", "failed");
}

void threshold(const std::string& p) {
  int v = std::stoi(p);
  if (v < 0 || v > 0xFFFFF) m.publish("threshold", "outside range");
  else {
    e.set(0, v);
    e.sync();
    met.alarm(v);
  }
}
