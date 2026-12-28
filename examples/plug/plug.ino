#include <cmath>
#include <cstdlib>
#include <esp_ota_ops.h>
#include "s60.h"
#include "timer.h"
#include "localtime.h"
#include "localnet.h"
#include "ota.h"
#include "mqtt.h"
#include "pool.h"
#include "eeprom.h"
#include "fixes.h"
#include "keys.h"
#include <AsyncDelay.h>
#include <sdkconfig.h>

#if !CONFIG_ESPTOOLPY_FLASHMODE_DIO
#error "build with Flash Mode DIO (ESPHome bootloader)"
#endif

#ifndef UNIT_NAME
#error "the unit name is missing: build with make <unit>, see PLUGS in the Makefile"
#endif

// Sonoff iPlug S60 (S60TPF), ESP32-C3
// build with Flash Mode DIO: the ESPHome bootloader runs the flash in DIO, with QIO flash reads fail (no eeprom, no OTA)
const char* name = UNIT_NAME;
const char* router = ROUTER;

localnet n(WIFI_NAME, WIFI_PWD, name, 5, false);
ota o(name, OTA_PWD);
class localtime l;

mqtt m(router, name, MQTT_BASE, MQTT_PWD);

pool p;

AsyncDelay dt_10s, dt_1m, dt_10m;

S60_plug s("plug");
timer t;

// limit (W), power on (0 off, 1 on, 2 last), last state; the timer after the sketch's words
#define E_LIMIT 0
#define E_BOOT 1
#define E_LAST 2
#define E_WORDS 8   // 3 used, 5 spare
eeprom e(E_WORDS + TIMER_WORDS);

extern "C" bool verifyRollbackLater() { return true; }   // no automatic confirm by the core after an OTA: cmd/validate

void setup() {
  n.begin();
  n.enable_ping(router);

  o.begin();

  l.begin();

  m.begin();
  m.subscribe("cmd/status", status);
  m.subscribe("cmd/refresh", refresh);
  m.subscribe("cmd/relay", [](const std::string& p) { s.on(std::atof(p.c_str()) > 0.5); });
  m.subscribe("cmd/limit", s_limit);
  m.subscribe("cmd/boot", s_boot);
  m.subscribe("cmd/update", update);
  m.subscribe("cmd/reset", [](const std::string&) { o.reset (); });
  m.subscribe("cmd/validate", [](const std::string&) { esp_ota_mark_app_valid_cancel_rollback(); });   // after an OTA, until then a reboot goes back to the previous firmware

  e.begin(0x4568, { 3500, 2 });

  s.alarm(e.get(E_LIMIT));

  t.begin(e, E_WORDS);
  t.register_callback(m);
  t.action([](uint8_t, bool on) { s.scheduled(on); });

  p.add(&s.meter());
  p.add(&s.outlet());
  p.begin();
  p.IIR(std::exp(-1/20.F)); // old readout accounts for 5%

  s.begin(e.get(E_BOOT) == 2 ? e.get(E_LAST) : e.get(E_BOOT));

  dt_10s.start(10000, AsyncDelay::MILLIS);
  dt_1m.start(60000, AsyncDelay::MILLIS);
  dt_10m.start(600000, AsyncDelay::MILLIS);
}

void loop() {
  n.loop();
  l.loop();

  m.loop();

  o.loop();
  s.loop();
  p.loop();

  if (s.changed()) {
    e.set(E_LAST, s.on());
    e.sync();
    m.publish("sensor/plug/On", s.on() ? "1.0" : "0.0");
    m.publish("sensor/plug/Alarm", s.alarm() ? "1.0" : "0.0");
  }

  if (dt_10s.isExpired()) {
    dt_10s.restart();
    t.check(l.time());
  }
  if (dt_1m.isExpired()) {
    dt_1m.restart();
    for (auto const& x: p.publish()) m.publish(x.first, x.second);
    m.ping(n.uptime());
  }
  if (dt_10m.isExpired()) {
    dt_10m.restart();
    m.publish("plug/limit", e.get(E_LIMIT));
    m.publish("plug/boot", e.get(E_BOOT));
    m.publish("plug/timer", t.programs());
  }
}


void status(const std::string& what) {
  if (what == "rev") m.publish("status", "Domoraz v0.3p");
  else if (what == "net") m.publish("status", n.status());
  else if (what == "ota") m.publish("status", "not implemented");
  else if (what == "time") m.publish("status", l.status());
  else if (what == "mqtt") m.publish("status", m.status());
  else if (what == "pool") m.publish("status", p.status());
  else if (what == "plug") m.publish("status", s.status());
  else if (what == "timer") m.publish("status", t.programs());
  else if (what == "eeprom") m.publish("status", e.status());
  else m.publish("status", "unknown");
}

void refresh(const std::string&) {
  dt_10m.expire();
}

void s_limit(const std::string& p) {
  int w = atoi(p.c_str());
  if (w < 1 || w > 3500) m.publish("limit", "out of range");
  else {
    e.set(E_LIMIT, w);
    e.sync();
    s.alarm(w);
  }
}

void s_boot(const std::string& p) {
  int b;
  if (p == "off") b = 0;
  else if (p == "on") b = 1;
  else if (p == "last") b = 2;
  else {
    m.publish("boot", "unknown");
    return;
  }
  e.set(E_BOOT, b);
  e.sync();
}

void update(const std::string& server) {
  if (n.update(server)) m.publish("update", "success");
  else m.publish("update", "failed");
}
