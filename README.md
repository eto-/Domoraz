# domoraz

A home automation system built on MQTT. It measures the rooms, runs the heating, waters
the garden, switches and meters the loads, and raises an alarm when something is wrong.
Everything runs on the local network and does not need any cloud service.

It is made of four parts, which share only the MQTT broker and the structure of the topics:

1. an Arduino library for ESP8266 and ESP32 (`src/`), connected to sensors/relays/optocouplers
   and Sonoff plugs;
2. Shelly devices with their own firmware, integrated with a simple script (`shelly/`);
3. Ruby daemons (`watchers/`), which supervise the system and send the notifications;
4. a Telegraf configuration (`influxdb/`), which stores all the measurements in InfluxDB.

## Devices

**Sensors.** Any number of sensors on a board, filtered and published once per minute:
BME280, BME680, DHT, DS18B20, HIH61xx, SCD4x (CO2) and an analog methane sensor with a
local buzzer. Some of them are there for safety: CO2 near the stove and methane in the kitchen.
The board of the methane sensor is in [`hardware/methane/`](hardware/methane/README.md).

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
in its place. It must be built with Flash Mode DIO (see `examples/plug/sketch.yaml`), because it runs on the
bootloader left by ESPHome.

**Shelly.** Shelly devices keep their firmware, since they do not depend on any cloud service and
can be used locally. They are integrated with a simple script, which runs on the device and publishes its measurements with the same syntax used by domoraz, under
`shelly/`. A Shelly power meter then looks like a Sonoff plug to everything that reads the data
(`<base>` is the configurable base topic of domoraz):

```
<base>/<unit>/sensor/plug/W
shelly/<unit>/sensor/plug/W
```

Commands use the native Shelly topics (`shelly/<unit>/command/switch:0`). The scripts and the setup
are in [`shelly/`](shelly/README.md).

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

Everything can be monitored and controlled from a phone with a generic MQTT app, such as
[IoT MQTT Panel](https://play.google.com/store/apps/details?id=snr.lab.iotmqttpanel.prod): no
dedicated app is needed.

<img src="images/app.png" width="320" alt="Temperatures of the rooms and methane alarm in IoT MQTT Panel">

## InfluxDB

The system is integrated with InfluxDB through Telegraf: the measurements of domoraz and Shelly
devices are stored with the same structure. The configuration and its
description are in [`influxdb/`](influxdb/README.md).

## Watchers

`watchdog.rb` notifies when a topic is silent for too long or a value is out of limits;
`camera.rb` turns Reolink cameras into an alarm, armed by the presence of the phones on the
network or from MQTT. Notifications go to Telegram and Pushover. Configuration and installation
are in [`watchers/`](watchers/README.md).

## Using the library

1. Clone the repository in the `libraries` folder of the Arduino sketchbook.
2. Install the libraries it uses: AsyncDelay, NTPClient, Time, Timezone, PubSubClient,
   OneWire, DallasTemperature, DHT sensor library, HIH61xx, Adafruit BME280, Adafruit BME680,
   SparkFun SCD4x, and ESP8266Ping or ESPping.
3. Start from one of the nodes described in [`examples/`](examples/README.md).

The structure of the code is described in [`src/`](src/README.md). The time zone is Central
European, set in `src/localtime.cpp`. MQTT is not encrypted: keep the broker on the local network.

## License

GPL v3, see `LICENSE`.
