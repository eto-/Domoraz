// OpenTherm test on D1 mini + master OpenTherm shield: the boiler data go to a telnet socket (port 23)
// in place of the serial line; CH off and DHW on are requested, nothing is written
#include <ESP8266WiFi.h>
#include <OpenTherm.h>
#include "localnet.h"
#include "ota.h"
#include "fixes.h"
#include "keys.h"
#include <AsyncDelay.h>

const char* name = "ot";

localnet n(WIFI_NAME, WIFI_PWD, name, 2);
ota o(name, OTA_PWD);

WiFiServer server(23);
WiFiClient client;

OpenTherm ot(4, 5);   // shield: in GPIO4 (D2), out GPIO5 (D1)
void IRAM_ATTR handle_interrupt() { ot.handleInterrupt(); }

AsyncDelay dt_1s(1000, AsyncDelay::MILLIS), dt_10s(10000, AsyncDelay::MILLIS);
uint32_t n_ok = 0, n_err = 0;

void read(const char* what, OpenThermMessageID id) {
  unsigned long r = ot.sendRequest(ot.buildRequest(OpenThermMessageType::READ_DATA, id, 0));
  if (!client) return;
  client.printf("%s: ", what);
  if (ot.getLastResponseStatus() == OpenThermResponseStatus::SUCCESS) client.printf("%.2f (0x%04x)\r\n", ot.getFloat(r), ot.getUInt(r));
  else client.printf("%s\r\n", ot.statusToString(ot.getLastResponseStatus()));
}

void setup() {
  n.begin();
  o.begin();
  server.begin();
  ot.begin(handle_interrupt);
}

void loop() {
  n.loop();
  o.loop();

  if (server.hasClient()) {
    if (client) client.stop();
    client = server.accept();
    client.printf("OpenTherm test, ok %u, errors %u\r\n", n_ok, n_err);
  }

  if (dt_1s.isExpired()) {
    dt_1s.restart();
    unsigned long r = ot.setBoilerStatus(false, true);
    bool ok = ot.getLastResponseStatus() == OpenThermResponseStatus::SUCCESS;
    ok ? n_ok++ : n_err++;
    if (client) {
      if (ok) client.printf("status: fault %d, CH %d, DHW %d, flame %d\r\n", ot.isFault(r), ot.isCentralHeatingActive(r), ot.isHotWaterActive(r), ot.isFlameOn(r));
      else client.printf("status: %s\r\n", ot.statusToString(ot.getLastResponseStatus()));
    }
  }

  if (dt_10s.isExpired()) {
    dt_10s.restart();
    read("slave config", OpenThermMessageID::SConfigSMemberIDcode);
    read("OT version", OpenThermMessageID::OpenThermVersionSlave);
    read("flow", OpenThermMessageID::Tboiler);
    read("return", OpenThermMessageID::Tret);
    read("DHW", OpenThermMessageID::Tdhw);
    read("modulation", OpenThermMessageID::RelModLevel);
  }
}
