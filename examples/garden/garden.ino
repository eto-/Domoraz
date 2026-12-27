#include <cmath>
#include "sensor_ds1w.h"
#include "localtime.h"
#include "localnet.h"
#include "ota.h"
#include "valves.h"
#include "mqtt.h"
#include "pool.h"
#include "eeprom.h"
#include "fixes.h"
#include "keys.h"
#include <AsyncDelay.h>

const char* name = "garden";
const char* router = ROUTER;

localnet n(WIFI_NAME, WIFI_PWD, name, 2);
ota o(name, OTA_PWD);
class localtime l;

mqtt m(router, name, MQTT_BASE, MQTT_PWD);

AsyncDelay dt_1m, dt_10m;

DS1W_sensor garden("garden", 1000, 2, { 0x28, 0xa4, 0xea, 0x22, 0x09, 0, 0, 0 });
DS1W_sensor cupboard("cupboard", 1000, 2, { 0x28, 0x75, 0x12, 0x22, 0x09, 0, 0, 0x6b });

uint8_t VALVE_PINS[] = {14, 12, 13, 15};  // 0 - front
					  // 1 - flowers
					  // 2 - back sides
					  // 3 - back central
valves v(VALVE_PINS, sizeof(VALVE_PINS));

pool p;
#define DS1W_PIN 5
//HIH61xx_sensor cupboard("cupboard", 30000);

eeprom e;

void setup() {
#ifdef DEBUG
  Serial.begin(115200);
  delay(100);
#endif

  n.begin();
  n.enable_ping(router);
  o.begin();

  l.begin();

  m.begin();
  m.subscribe("cmd/status", status);
  m.subscribe("cmd/refresh", refresh);
  m.subscribe("cmd/active", active);
  m.subscribe("cmd/force", t_force);
  m.subscribe("cmd/disable", t_disable);
  m.subscribe("cmd/group", t_group);
  m.subscribe("cmd/valve", t_valve);
  m.subscribe("cmd/dump", [](const std::string&) { v.dump (); });
  m.subscribe("cmd/duration", t_duration);
  m.subscribe("cmd/reset", [](const std::string&) { o.reset (); });

  e.begin(0x2345, { 1, 0, 1, 1, 1, 1, 15 }); // program, disable, enable valves, duration

  v.begin();
  reprogram(e.get(6));
  v.program_group(e.get(0));
  v.disable(e.get(1));
  for(uint8_t i = 0; i < 4; i++) v.enable(i, e.get(i + 2));

  p.add(&garden);
  p.add(&cupboard);
  p.begin();
  p.IIR(std::exp(-1/20.F)); // old readout accounts for 5%

  dt_1m.start(60000, AsyncDelay::MILLIS);
  dt_10m.start(600000, AsyncDelay::MILLIS);
  //dt_10m.start(10000, AsyncDelay::MILLIS);
}

void loop() {
  n.loop();
  l.loop();

  m.loop();

  o.loop();
  v.loop();
  p.loop();

  if (dt_1m.isExpired()) {
    dt_1m.restart();
    v.schedule(l.time());
    for (auto const& x: p.publish()) m.publish(x.first, x.second);
    m.ping(n.uptime());
  }
  if (dt_10m.isExpired()) {
    dt_10m.restart();
    m.publish("n", v.status());
    m.publish("valves/disable", v.disable());
    m.publish("valves/group", v.program_group());
    m.publish("valves/duration", e.get(6));
    for (int i = 0; i < 4; i++) {
      m.publish("valves/running", std::to_string(i) + " " + std::to_string(v.running(i)));
      m.publish("valves/enable", std::to_string(i) + " " + std::to_string(v.enable(i)));
      m.publish("valves/force", std::to_string(i) + " " + std::to_string(v.force(i)));
    }
  }
}


void status(const std::string& what) {
  if (what == "rev") m.publish("status", "Domoraz v0.6d"); 
  else if (what == "net") m.publish("status", n.status());
  else if (what == "ota") m.publish("status", "not implemented");
  else if (what == "time") m.publish("status", l.status()); 
  else if (what == "mqtt") m.publish("status", m.status());
  else if (what == "pool") m.publish("status", p.status());
  else if (what == "ids") m.publish("status", garden.ids());
  else if (what == "valves") m.publish("status", v.status());
  else if (what == "eeprom") m.publish("status", e.status());
  else m.publish("status", "unknown"); 
}

void refresh(const std::string&) {
  dt_10m.expire();
}

void active(const std::string&) {
  m.publish("valves", v.active_programs());
}

void t_force(const std::string& p) {
  if (p.size() == 3) {
    bool b = p[2] == '1';
    int ch = p[0] - 0x30;
    if (ch >= 0 && ch <= 9) return v.force(ch, b);
  }
  m.publish("force", "unknown"); 
}

void t_disable(const std::string& p) {
  bool s = (p == "1");
  if (s == e.get(1)) return;
  e.set(1, s);
  e.sync();
  v.disable(e.get(1));
}

void t_group(const std::string& p) {
  if (p.size() != 1) m.publish("group", "malformed"); 
  else {
    int g = p[0] - 0x30;
    if (g < 0 || g > 10) m.publish("group", "unknown");
    e.set(0, g);
    e.sync();
    v.program_group(e.get(0));
  }
}

void t_valve(const std::string& p) {
  if (p.size() == 3) {
    bool b = p[2] == '1';
    int ch = p[0] - 0x30;
    if (ch >= 0 && ch < 4) {
      e.set(ch + 2, b);
      e.sync();
      v.enable(ch, e.get(ch + 2));
      return;
    }
  } 
  m.publish("valve", "unknown"); 
}

void t_duration(const std::string& p) {
  int16_t v = std::stoi(p);
  if (v > 0 && v < 60) {
    e.set(6, v);
    e.sync();
    reprogram(v);
  } else m.publish("duration", "unknown"); 
}

void reprogram(uint8_t duration) {
  v.wipe();
  unsigned short order[] = {2, 3, 0, 1}; // back sides (2), back central (3), front (0), flowers (1)

  for (uint8_t i = 0; i < 4; i++) {  // 0 = flowers morning, 1 = all morning, 2 = all morning + flower afternoon, 3 = all monding & afternoon, 4 = all halfweek, 5 = flowers morning + other halfweek, 6 = flowers % 4d
    unsigned short ch = order[i];
    short len = (ch == 1) ? duration / 2 : duration;

    uint8_t w1[] = { 6, 0 };
    if (ch == 1) v.program_week(ch, 0, w1, 0, len);
    v.program_week(ch, 1, w1, i * 45, len);
    v.program_week(ch, 2, w1, i * 45, len);
    v.program_week(ch, 3, w1, i * 45, len);
    v.program_week(ch, 4, w1, i * 45, len, 2);
    v.program_week(ch, 5, w1, i * 45, len, 2 * (ch != 1));
    if (ch == 1) v.program_week(ch, 6, w1, 0, len, 4);

    uint8_t w2[] = { 19, 0 };
    if (ch == 1) v.program_week(ch, 2, w2, 0, len);
    v.program_week(ch, 3, w2, i * 45, len);
  }
}
