# InfluxDB integration

`telegraf.conf` configures Telegraf to read the measurements from MQTT and write them to
InfluxDB. A new domoraz or Shelly device is stored without any change to the file.

## Data structure

Everything is in the measurement `sensor`, with one field for each quantity:

| Source | Topic | `unit` | `sub` | Fields |
|---|---|---|---|---|
| domoraz | `<base>/<unit>/sensor/<sub>/<quantity>` | device | sensor | `T`, `RH`, `P`, `W`, ... |
| Shelly script | `shelly/<unit>/sensor/<sub>/<quantity>` | device | sensor | as above |
| zigbee2mqtt | `<base>/zigbee/<unit>/<sub>/<property>` | from the name | from the name | `T`, `RH`, `On` |
| zigbee2mqtt | `<base>/zigbee/<unit>/<sub>/<property>` | from the name | `dev` | `Bat`, `LQI` |

The uptime of the domoraz devices goes in the measurement `mqtt`, field `ping`.

## Setup

1. Fill the output section with the address, organization and bucket of your InfluxDB.
2. Replace `domoraz` in the topics if your MQTT base is different.
3. Define `INFLUX_TOKEN`, `MQTT_USER` and `MQTT_PASSWORD` in the environment of Telegraf
   (`/etc/default/telegraf` with the Debian package).
4. Copy the file to `/etc/telegraf/telegraf.conf` and restart Telegraf.

For Zigbee, set in zigbee2mqtt the base topic to `<base>/zigbee` and the output to `attribute`,
and name the devices `<unit>/<sub>`, for example `balcony/env`. Without Zigbee devices, inputs 2 and 3
can be removed.

## Example

The temperatures of all the rooms in the last day:

```
from(bucket: "domoraz")
  |> range(start: -1d)
  |> filter(fn: (r) => r._measurement == "sensor" and r.sub == "env" and r._field == "T")
```
