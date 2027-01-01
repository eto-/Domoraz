# Nodes

The firmware of the nodes of my house, to be used as a starting point: pins, sensor addresses
and programs have to be adapted.

| Sketch | Hardware | Function |
|---|---|---|
| `bed` | DS18B20 | temperature |
| `cellar` | DHT22 | temperature and humidity |
| `ina` | BME280 | temperature, humidity and pressure |
| `lounge` | BME680 | temperature, humidity, pressure and gas resistance |
| `stove` | SCD4x | safety for the stove: CO2 in the room, with temperature and humidity |
| `kitchen` | DHT22, analog methane sensor, buzzer | safety for gas leaks: methane with a local alarm, with temperature and humidity |
| `thermo` | relay, DS18B20 bus | heating, with the temperatures of boiler pipes and tank |
| `garden` | four valves, DS18B20 | irrigation |
| `plug` | Sonoff S60 (S60TPF) | metering plug with timer and overload protection |

The CO2 near the stove is used to check that the flame stays confined in the stove and that no
fire is starting: normal values are below 2000 ppm. Carbon monoxide is not measured yet. These
sensors do not replace certified smoke, CO and gas detectors.

## Commands

They are sent to `<base>/<unit>/cmd/<command>`. All the nodes have:

| Command | Payload | Function |
|---|---|---|
| `status` | `rev`, `net`, `time`, `mqtt`, `pool` | answers on `status` |
| `refresh` | | publishes now the slow data (state and settings, every 10 minutes) |
| `update` | URL of a directory | downloads `<unit>.bin` from there over HTTP and installs it |
| `reset` | | restarts the node |

`garden` has no `update`. The specific commands are:

| Sketch | Command | Payload |
|---|---|---|
| `kitchen` | `threshold` | sensor resistance below which the buzzer sounds (Ohm) |
| `thermo` | `force`, `disable` | `1` or `0`: always on, always off |
| | `start`, `stop` | `1`: starts the next program early, stops the current one |
| | `group` | number of the program group, 0 to 8; 0 has no programs and keeps only the minimum temperature |
| | `hysteresys` | 0.5 to 5 (°C) |
| | `program` | `<id> <groups> <days> <hh:mm> <hh:mm> <t>`: defines a weekly program (id 0 to 15, groups as digits from 1 to 8, days as digits with 0 for Sunday, 5 to 30 °C), e.g. `1 1 12345 16:00 20:30 19.5`; `<id> 0` clears it |
| `garden` | `force` | `<valve> <0\|1>`: opens the valve, for 15 minutes at most |
| | `valve` | `<valve> <0\|1>`: enables the valve in the programs |
| | `disable` | `1` or `0`: keeps all the valves closed |
| | `group`, `duration` | number of the program group, minutes for each valve |
| `plug` | `relay` | `1` or `0` |
| | `limit` | maximum power (W) |
| | `boot` | `off`, `on` or `last`: state at power on |
| | `timer/program` | `<id> <hh:mm> <on\|off>`: defines an event |
| | `timer/enable` | `<id> <0\|1>` |
| | `timer/day` | `<wday> <id>`: adds the event to a day (0 is Sunday, -1 every day), `-<id>` removes it, `0` clears the day |
| | `validate` | confirms a new firmware: without it, a restart goes back to the previous one |

## Credentials

All the sketches include `keys.h`, to be written once in `src/`. It is ignored by git:

```cpp
#define WIFI_NAME "..."
#define WIFI_PWD "..."
#define OTA_PWD "..."
#define ROUTER "..."      // MQTT broker, also pinged to check the network
#define MQTT_BASE "..."   // MQTT user, also the base of the topics
#define MQTT_PWD "..."
```

## Build

The board of each node is in its `sketch.yaml` (D1 mini, Huzzah or the ESP32-C3 of the Sonoff plug),
which `arduino-cli` reads by itself. From the root of the repository:

```
make -k                                         # compiles all the nodes
make thermo                                     # compiles one
make s60b                                       # compiles `plug` with the unit name s60b
make upload-thermo                              # compiles and uploads it over WiFi
```

The same firmware runs on more plugs, so `plug` has no unit name of its own and does not compile without
one: the list of the plugs is `PLUGS` in the `Makefile`.

The firmware goes in `build/`, which is ignored by git because it contains the credentials.

The upload uses ArduinoOTA, with the password in `keys.h`: the first one on a new board has to be done
with the serial port. A node can also update itself with the `update` command.
