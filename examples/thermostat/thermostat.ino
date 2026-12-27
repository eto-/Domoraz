#include <cmath>
#include "sensor_ds1w.h"
#include "localtime.h"
#include "localnet.h"
#include "ota.h"
#include "thermostat.h"
#include "mqtt.h"
#include "pool.h"
#include "eeprom.h"
#include "fixes.h"
#include "keys.h"
#include <AsyncDelay.h>

const char* name = "thermo";
const char* router = ROUTER;

localnet n(WIFI_NAME, WIFI_PWD, name, 2);
ota o(name, OTA_PWD);
class localtime l;

mqtt m(router, name, MQTT_BASE, MQTT_PWD);

AsyncDelay dt_1m, dt_10m;

thermostat t(12, 14, 0);

pool p;
#define DS1W_PIN 5
DS1W_sensor hall("hall", 1000, DS1W_PIN, {0x28, 0x4f, 0xe2, 0x22, 0x09, 0, 0, 0xef});
DS1W_sensor heating("heating", 1000, DS1W_PIN, {0x28, 0x66, 0xda, 0x22, 0x09, 0, 0, 0x75});
DS1W_sensor down("down", 1000, DS1W_PIN, {0x28, 0x80, 0x7f, 0x23, 0x09, 0, 0, 0x80});
DS1W_sensor tank("tank", 1000, DS1W_PIN, {0x28, 0x56, 0x80, 0x23, 0x09, 0, 0, 0x3f});
DS1W_sensor cold("cold", 1000, DS1W_PIN, {0x28, 0xce, 0x1f, 0x23, 0x09, 0, 0, 0xf7});
DS1W_sensor hot("hot", 1000, DS1W_PIN, {0x28, 0xfd, 0x4d, 0x23, 0x09, 0, 0, 0x55});
DS1W_sensor up("up", 1000, DS1W_PIN, {0x28, 0xcf, 0xac, 0x23, 0x09, 0, 0, 0xc1});
DS1W_sensor ret("return", 1000, DS1W_PIN, {0x28, 0xaf, 0xe6, 0x22, 0x09, 0, 0, 0xd9});


eeprom e;

void setup() {
#ifdef DEBUG
  Serial.begin(115200);
  delay(100);
#endif

  n.begin();
  n.enable_ping(router);
//  n.enable_heartbeat("");

  o.begin();

  l.begin();

  m.begin();
  m.subscribe("cmd/status", status);
  m.subscribe("cmd/refresh", refresh);
  m.subscribe("cmd/force", t_force);
  m.subscribe("cmd/start", t_start);
  m.subscribe("cmd/stop", t_stop);
  m.subscribe("cmd/disable", t_disable);
  m.subscribe("cmd/group", t_group);
  m.subscribe("cmd/hysteresys", t_hysteresys);
  m.subscribe("cmd/update", update);
  m.subscribe("cmd/reset", [](const std::string&) { o.reset (); });

  e.begin(0x3456, { 1, 0, 1000 }); // program, disable, histeresys (in mK)

  t.begin();
  t.set_min(8);
  t.hysteresis(e.get(2) / 1000.F);

  unsigned char w1[] = { 6, 0, 7, 30 };
  t.program_week(19, 1, w1, w1 + 2, false);
  t.program_week(19, 1, w1, w1 + 2, true);

  unsigned char w2[] = { 16, 0, 20, 30 };
  t.program_week(19.5, 1, w2, w2 + 2, false);

  unsigned char w3[] = { 9, 0, 20, 30 };
  t.program_week(19.5, 1, w3, w3 + 2, true);

  unsigned char w4[] = { 7, 0, 20, 30 };
  t.program_week(19, 2, w4, w4 + 2, false);
  t.program_week(19, 2, w4, w4 + 2, true);
  t.program_week(14.5, 3, w4, w4 + 2, false);
  t.program_week(14.5, 3, w4, w4 + 2, true);

  t.program_group(e.get(0));
  t.disable(e.get(1));

  p.add(&hall);
  p.add(&heating);
  p.add(&down);
  p.add(&tank);
  p.add(&cold);
  p.add(&hot);
  p.add(&up);
  p.add(&ret);
  
  p.begin();
  p.IIR(std::exp(-1/20.F)); // old readout accounts for 5%

  m.publish("ds1w", hall.ids());

  dt_1m.start(60000, AsyncDelay::MILLIS);
  dt_10m.start(600000, AsyncDelay::MILLIS);
}

void loop() {
  n.loop();
  l.loop();

  m.loop();

  o.loop();
  t.loop();
  p.loop();

  if (dt_1m.isExpired()) {
    dt_1m.restart();
    t.set_t(hall.value(0), l.time());
    for (auto const& x: p.publish()) m.publish(x.first, x.second);
    m.ping(n.uptime());
  }
  if (dt_10m.isExpired()) {
    dt_10m.restart();
    m.publish("thermostat/on", t.on());
    m.publish("thermostat/force", t.force());
    m.publish("thermostat/disable", t.disable());
    m.publish("thermostat/start", t.start());
    m.publish("thermostat/stop", t.stop());
    m.publish("thermostat/group", t.program_group());
    m.publish("thermostat/id", t.program_id());
    m.publish("thermostat/next_id", t.next_id());
    m.publish("thermostat/prg", t.current_program());
    m.publish("thermostat/next", t.next_program());
  }
}


void status(const std::string& what) {
  if (what == "rev") m.publish("status", "Domoraz v0.5c"); 
  else if (what == "net") m.publish("status", n.status());
  else if (what == "ota") m.publish("status", "not implemented");
  else if (what == "time") m.publish("status", l.status()); 
  else if (what == "mqtt") m.publish("status", m.status());
  else if (what == "pool") m.publish("status", p.status());
  else if (what == "ids") m.publish("status", hall.ids());
  else if (what == "thermostat") m.publish("status", t.status());
  else if (what == "eeprom") m.publish("status", e.status());
  else m.publish("status", "unknown"); 
}

void refresh(const std::string&) {
  dt_10m.expire();
}

void t_force(const std::string& p) {
  t.force(p == "1");
}

void t_start(const std::string& p) {
  t.start(p == "1");
}

void t_stop(const std::string& p) {
  t.stop(p == "1");
}

void t_disable(const std::string& p) {
  bool s = (p == "1");
  if (s == e.get(1)) return;
  e.set(1, s);
  e.sync();
  t.disable(e.get(1));
}

void t_group(const std::string& p) {
  if (p.size() != 1) m.publish("group", "malformed"); 
  else {
    int g = p[0] - 0x30;
    if (g < 0 || g > 3) m.publish("group", "unknown");
    e.set(0, g);
    e.sync();
    t.program_group(e.get(0));
  }
}

void t_hysteresys(const std::string& p) {
  float h = std::stof(p);
  if (h < 0.5 || h > 5) m.publish("hysteresys", "out of range"); 
  else {
    int g = p[0] - 0x30;
    e.set(2, int(h * 1000));
    e.sync();
    t.program_group(e.get(2) / 1000.F);
  }
}
void update(const std::string& server) {
  if (n.update(server)) m.publish("update", "success");
  else m.publish("update", "failed");
}
