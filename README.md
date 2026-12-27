# domoraz

The home automation of my house: self-built nodes based on ESP8266 and ESP32,
which read sensors, run the heating and water the garden. They talk only MQTT,
on the local network, with no cloud service involved.

The thermostat and the valves run their weekly programs on the node itself, with
the time from NTP: the programs do not depend on the MQTT broker.

This repository is an Arduino library (`src/`) with the firmware of each node (`examples/`).

## Nodes

| Example | Function |
|---|---|
| `bed`, `cellar`, `ina`, `lounge`, `stove` | room sensors (temperature, humidity, pressure, CO2, depending on the node) |
| `kitchen` | temperature, humidity and methane, with an alarm threshold |
| `thermostat` | heating control with weekly programs, and temperatures of the boiler pipes |
| `garden` | four irrigation valves with weekly programs |
| `plug` | Sonoff S60 plug (S60TPF, ESP32-C3): power meter, relay, timer and overload alarm |
| `ot_test` | OpenTherm test for the boiler, read over a TCP socket |

Supported sensors: BME280, BME680, DHT, DS18B20, HIH61xx, SCD4x, CSE7766 (power meter)
and an analog methane sensor.

## MQTT topics

Each node publishes under `<base>/<node>/`, where `<base>` is the MQTT user name:

| Topic | Content |
|---|---|
| `sensor/<sensor>/<quantity>` | measurements, once per minute |
| `mqtt/ping` | uptime in seconds |
| `cmd/<command>` | commands to the node |
| `status` | answer to `cmd/status` |

For example `domoraz/lounge/sensor/env/T`. The quantities are `T` (°C), `RH` (%), `P` (mbar),
`CO2` (ppm), `V`, `I` (A), `W`, `On`, `Alarm`, `R` and `Rs` (gas sensor resistances).

Common commands are `status` (payload `rev`, `net`, `time`, `mqtt` or `pool`), `refresh` and
`reset`. Those specific to a node are in the `setup()` of its sketch; for example this
opens the first valve of the garden within a minute, for at most 15 minutes:

```
mosquitto_pub -h <broker> -u <user> -P <password> -t domoraz/garden/cmd/force -m "0 1"
```

## Installation

1. Clone the repository in the `libraries` folder of the Arduino sketchbook.
2. Install the libraries it uses: AsyncDelay, NTPClient, Time, Timezone, PubSubClient,
   OneWire, DallasTemperature, DHT sensor library, HIH61xx, Adafruit BME280, Adafruit BME680,
   SparkFun SCD4x, ESP8266Ping or ESPping, and OpenTherm for `ot_test`.
3. Write a `keys.h` next to the sketch (it is ignored by git):

```cpp
#define WIFI_NAME "..."
#define WIFI_PWD "..."
#define OTA_PWD "..."
#define ROUTER "..."      // MQTT broker, also pinged to check the network
#define MQTT_BASE "..."   // MQTT user, also the base of the topics
#define MQTT_PWD "..."
```

The board options I use are in `fqbn/`. After the first upload the firmware can be updated over WiFi.

Pins, sensor addresses and programs are those of my house: take the sketches as a starting
point. The time zone is Central European, set in `src/localtime.cpp`.

MQTT is not encrypted: keep the broker on the local network.

## License

GPL v3, see `LICENSE`.
