#include <cmath>
#include <cstdio>
#include <cstdlib>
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


// group, disable, hysteresys (in mK), then 3 words for each program
#define E_BASE 3
eeprom e(E_BASE + 3 * MAX_PROGRAMS);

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
  m.subscribe("cmd/program", t_program);
  m.subscribe("cmd/update", update);
  m.subscribe("cmd/reset", [](const std::string&) { o.reset (); });

  e.begin(0x3456, { 1, 0, 1000 }); // program, disable, histeresys (in mK)

  t.begin();
  t.set_min(8);
  t.hysteresis(e.get(2) / 1000.F);

  for (uint8_t i = 0; i < MAX_PROGRAMS; i++) t.program(i, load_program(i));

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
  if (what == "rev") m.publish("status", "Domoraz v1.01"); 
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
    if (g < 0 || g > 8) return m.publish("group", "unknown");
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
    t.hysteresis(e.get(2) / 1000.F);
  }
}

// a program in 3 words: bits 0-10 start and stop (minute of the day), 11-14 groups 1-4 and 5-8; then 0-6 days, 7-15 temperature (in 0.1 C)
thermostat::entry load_program(uint8_t id) {
  uint16_t w[3];
  for (uint8_t i = 0; i < 3; i++) w[i] = e.get(E_BASE + 3 * id + i);
  uint16_t start = w[0] & 0x7FF, stop = w[1] & 0x7FF;
  thermostat::entry r;
  r.t = (w[2] >> 7) / 10.F;
  r.program_groups = ((w[0] >> 11) & 0x0F) | ((w[1] >> 7) & 0xF0);
  r.wdays = w[2] & 0x7F;
  r.start_h = start / 60;
  r.start_m = start % 60;
  r.stop_h = stop / 60;
  r.stop_m = stop % 60;
  return r;
}

void save_program(uint8_t id) {
  const thermostat::entry& r = t.program(id);
  e.set(E_BASE + 3 * id, (r.start_h * 60 + r.start_m) | ((r.program_groups & 0x0F) << 11));
  e.set(E_BASE + 3 * id + 1, (r.stop_h * 60 + r.stop_m) | ((r.program_groups & 0xF0) << 7));
  e.set(E_BASE + 3 * id + 2, r.wdays | (std::lround(r.t * 10) << 7));
  e.sync();
}

// digits from first to last as a mask, 0 if there is anything else
uint8_t parse_mask(const char* s, char first, char last) {
  uint8_t mask = 0;
  for (; *s; s++) {
    if (*s < first || *s > last) return 0;
    mask |= 1 << (*s - first);
  }
  return mask;
}

// "<id> <groups> <days> <hh:mm> <hh:mm> <t>", groups (1-8) and days (0-6, 0 = sunday) as digits; "<id> 0" clears the program
void t_program(const std::string& p) {
  int id, h0, m0, h1, m1;
  char groups[9], days[8], temp[8];
  int n = sscanf(p.c_str(), "%d %8s %7s %d:%d %d:%d %7s", &id, groups, days, &h0, &m0, &h1, &m1, temp);
  thermostat::entry r{};

  if (n == 8) {
    r.t = std::lround(std::atof(temp) * 10) / 10.F;
    r.program_groups = parse_mask(groups, '1', '8');
    r.wdays = parse_mask(days, '0', '6');
    if (r.t < 5 || r.t > 30 || !r.program_groups || !r.wdays || h0 < 0 || h0 > 23 || m0 < 0 || m0 > 59 ||
        h1 < 0 || h1 > 24 || m1 < 0 || m1 > 59 || h1 * 60 + m1 > 1440) return m.publish("program", "out of range");
    r.start_h = h0;
    r.start_m = m0;
    r.stop_h = h1;
    r.stop_m = m1;
  } else if (n != 2 || std::string(groups) != "0") return m.publish("program", "malformed");

  if (id < 0 || id >= MAX_PROGRAMS || !t.program(id, r)) return m.publish("program", "out of range");
  save_program(id);
  m.publish("program", "ok");
}

void update(const std::string& server) {
  if (n.update(server)) m.publish("update", "success");
  else m.publish("update", "failed");
}
