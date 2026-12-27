#include <cmath>
#include "sensor_ds1w.h"
#include "localtime.h"
#include "localnet.h"
#include "ota.h"
#include "mqtt.h"
#include "pool.h"
#include "fixes.h"
#include "keys.h"
#include <AsyncDelay.h>

const char* name = "bed";
const char* router = ROUTER;

localnet n(WIFI_NAME, WIFI_PWD, name, 13, false);
ota o(name, OTA_PWD);
class localtime t;

mqtt m(router, name, MQTT_BASE, MQTT_PWD);

pool p;

AsyncDelay dt_1m, dt_10m;

//DHT_sensor s("hall", 1000, 4, DHT22);
DS1W_sensor s("env", 1000, D7); 
//BME280_sensor s("env", 1000);

void setup() {
#ifdef DEBUG
  Serial.begin(115200);
  delay(100);
#endif

  n.begin();
  n.enable_ping(router);
  n.blink(false);

  o.begin();

  t.begin();

  m.begin();
  m.subscribe("cmd/status", status);
  m.subscribe("cmd/refresh", refresh);
  m.subscribe("cmd/update", update);
  m.subscribe("cmd/reset", [](const std::string&) { o.reset (); });

  p.add(&s);
  p.begin();
  p.IIR(std::exp(-1/20.F)); // old readout accounts for 5%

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
  else m.publish("status", "unknown"); 
}

void refresh(const std::string&) {
  dt_10m.expire();
}

void update(const std::string& server) {
  if (n.update(server)) m.publish("update", "success");
  else m.publish("update", "failed");
}
