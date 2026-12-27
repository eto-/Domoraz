# domoraz

A home automation system built on MQTT. It measures the rooms, runs the heating, waters
the garden, switches and meters the loads, and raises an alarm when something is wrong.
Everything runs on the local network and does not need any cloud service.

It is made of four parts, which share only the MQTT broker and the structure of the topics:

1. an Arduino library for ESP8266 and ESP32 (`src/`), connected to sensors/relays/optocouplers
   and Sonoff plugs;
2. Shelly devices with their own firmware, integrated with a simple script;
3. Ruby daemons (`watchers/`), which supervise the system and send the notifications;
4. a Telegraf configuration (`telegraf.conf`), which stores all the measurements in InfluxDB.

## Devices

**Sensors.** Any number of sensors on a board, filtered and published once per minute:
BME280, BME680, DHT, DS18B20, HIH61xx, SCD4x (CO2) and an analog methane sensor with a
local buzzer.

**Thermostat.** Drives the boiler with weekly programs, hysteresis and a minimum temperature.
It can be forced, started early or stopped from MQTT.

**Irrigation valves.** Up to four valves with weekly programs in selectable groups. A valve
can be opened by hand from MQTT, and it closes by itself after 15 minutes at most.

**Sonoff S60 plugs (S60TPF).** The library replaces the original firmware, and with it the
connection to the manufacturer's cloud. The plug has:

1. voltage, current and power measurement;
2. relay control from MQTT and from the button;
3. overload protection: above a configurable power the relay opens and an alarm is published;
4. up to 15 weekly on/off events, stored on the plug;
5. a configurable state at power on (off, on or last).

The plug is first converted to ESPHome over WiFi, without opening it, with
[firmware-liberator](https://github.com/adamsthws/firmware-liberator); then domoraz is loaded
in its place. It must be built with Flash Mode DIO (see `fqbn/s60`), because it runs on the
bootloader left by ESPHome.

**Shelly.** Shelly devices keep their firmware and are integrated with a simple script, which
runs on the device and publishes its measurements with the same syntax used by domoraz, under
`shelly/`. A Shelly power meter then looks like a Sonoff plug to everything that reads the data
(`<base>` is the configurable base topic of domoraz):

```
<base>/<unit>/sensor/plug/W
shelly/<unit>/sensor/plug/W
```

Commands use the native Shelly topics (`shelly/<unit>/command/switch:0`).

The programs of thermostat, valves and plugs run on the device, with the time from NTP: they
do not depend on the MQTT broker.

## MQTT topics

Each unit publishes under `<base>/<unit>/`. The base is configurable: it is the last argument
of the `mqtt` constructor, or the MQTT user name if omitted.

| Topic | Content |
|---|---|
| `sensor/<sensor>/<quantity>` | measurements |
| `mqtt/ping` | uptime in seconds |
| `cmd/<command>` | commands to the unit |
| `status` | answer to `cmd/status` |

The quantities are `T` (°C), `RH` (%), `P` (mbar), `CO2` (ppm), `V`, `I` (A), `W`, `On`, `Alarm`,
`R` and `Rs` (gas sensor resistances).

## InfluxDB

With `telegraf.conf` the measurements of domoraz and Shelly devices go from MQTT to InfluxDB,
with no change when a new device is added. Zigbee sensors are included too, through
zigbee2mqtt, with their quantities renamed to those of domoraz.

The file has only the inputs and the processing: add the `outputs.influxdb_v2` section of your
server.

Everything is in the measurement `sensor`, with the tags `unit` and `sub` (the sensor) and one
field for each quantity. For example the temperatures of all the rooms:

```
from(bucket: "domoraz")
  |> range(start: -1d)
  |> filter(fn: (r) => r._measurement == "sensor" and r.sub == "env" and r._field == "T")
```

## Watchers

`watchdog.rb` checks the topics: it notifies when one is silent for too long or when a value
is out of limits, and again when it recovers. It works with any MQTT source, not only domoraz.

`camera.rb` turns Reolink cameras into an alarm: it receives their emails and notifies the
detections, with the picture, only when armed. Arming can be automatic, from the presence
of the phones on the network, or set from MQTT.

Notifications go to Telegram, the urgent ones also to Pushover. Each daemon reads a JSON
configuration file, not included here, and runs as a systemd service (`watcher@.service`).
They need Ruby with the `mqtt` gem; `camera.rb` also needs dnsmasq as DHCP server.

## Using the library

1. Clone the repository in the `libraries` folder of the Arduino sketchbook.
2. Install the libraries it uses: AsyncDelay, NTPClient, Time, Timezone, PubSubClient,
   OneWire, DallasTemperature, DHT sensor library, HIH61xx, Adafruit BME280, Adafruit BME680,
   SparkFun SCD4x, ESP8266Ping or ESPping, and OpenTherm for `ot_test`.
3. Start from one of the sketches in `examples/`, which are written for my house: pins,
   sensor addresses and programs have to be adapted. The board options are in `fqbn/`.
4. Write a `keys.h` next to the sketch (it is ignored by git):

```cpp
#define WIFI_NAME "..."
#define WIFI_PWD "..."
#define OTA_PWD "..."
#define ROUTER "..."      // MQTT broker, also pinged to check the network
#define MQTT_BASE "..."   // MQTT user, also the base of the topics
#define MQTT_PWD "..."
```

After the first upload the firmware can be updated over WiFi. The time zone is Central
European, set in `src/localtime.cpp`. MQTT is not encrypted: keep the broker on the local network.

## License

GPL v3, see `LICENSE`.
