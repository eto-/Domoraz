# Code structure

A sketch creates the objects it needs, connects them in `setup()` and calls their `loop()`.
Nothing blocks for long: the periodic actions use AsyncDelay.

## Infrastructure

| File | Class | Function |
|---|---|---|
| `localnet` | `localnet` | WiFi connection, periodic ping with reconnection, status LED, uptime, update over HTTP |
| `mqtt` | `mqtt` | connection to the broker, `publish()`, `subscribe()` with a callback for each command |
| `localtime` | `localtime` | time from NTP, with time zone and daylight saving time |
| `ota` | `ota` | ArduinoOTA and restart |
| `eeprom` | `eeprom` | settings kept at power off: 16-bit words with a key, which restores the defaults when it changes |
| `fixes.h` | | `std::to_string` for the ESP cores |

## Sensors

| File | Class | Function |
|---|---|---|
| `sensor` | `sensor` | base class: name, refresh period, list of measures and their publication |
| `IIR` | `IIR` | low pass filter of a measure |
| `pool` | `pool` | set of sensors, handled as one |
| `sensor_*` | `BME280_sensor`, `BME680_sensor`, `DHT_sensor`, `DS1W_sensor`, `HIH61xx_sensor`, `SCD4X_sensor`, `CSE7766_sensor`, `methane_sensor` | one for each type of sensor |
| `relay` | `relay` | output, published as a sensor with the measure `On` |

A new sensor derives from `sensor`: `begin()` starts the hardware and defines the measures
(`property` is the last part of the topic), `loop()` updates their values. The filtering and
the publication on `sensor/<sensor>/<property>` are in the base class.

## Actuators

| File | Class | Function |
|---|---|---|
| `thermostat` | `thermostat` | up to 16 weekly programs, each in one or more groups, hysteresis, minimum temperature; one output, or two for a latching relay |
| `valves` | `valves` | weekly programs in groups for up to 4 valves, manual opening limited to 15 minutes |
| `timer` | `timer` | up to 15 weekly on/off events, saved in the eeprom and programmed from MQTT |
| `s60` | `S60_plug` | Sonoff S60 plug: `CSE7766_sensor`, `relay`, button and overload alarm (ESP32 only) |

## Minimal sketch

```cpp
#include "sensor_bme280.h"
#include "localnet.h"
#include "mqtt.h"
#include "pool.h"
#include "fixes.h"
#include "keys.h"
#include <AsyncDelay.h>

const char* name = "room";

localnet n(WIFI_NAME, WIFI_PWD, name, 2);         // 2: LED pin
mqtt m(ROUTER, name, MQTT_BASE, MQTT_PWD);
BME280_sensor s("env", 1000);                     // read every 1000 ms
pool p;
AsyncDelay dt_1m;

void setup() {
  n.begin();
  m.begin();
  p.add(&s);
  p.begin();
  dt_1m.start(60000, AsyncDelay::MILLIS);
}

void loop() {
  n.loop();
  m.loop();
  p.loop();
  if (dt_1m.isExpired()) {
    dt_1m.restart();
    for (auto const& x: p.publish()) m.publish(x.first, x.second);
  }
}
```
