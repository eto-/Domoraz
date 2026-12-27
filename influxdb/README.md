# InfluxDB integration

`telegraf.conf` configures Telegraf to read the measurements from MQTT and write them to
InfluxDB. A new domoraz or Shelly device is stored without any change to the file.

## Data structure

Everything is in the measurement `sensor`, with one field for each quantity:

| Source | Topic | `unit` | `sub` | Fields |
|---|---|---|---|---|
| domoraz | `<base>/<unit>/sensor/<sub>/<quantity>` | device | sensor | `T`, `RH`, `P`, `W`, ... |
| Shelly script | `shelly/<unit>/sensor/<sub>/<quantity>` | device | sensor | as above |

The uptime of the domoraz devices goes in the measurement `mqtt`, field `ping`.

## Setup

1. Fill the output section with the address, organization and bucket of your InfluxDB. It can be
   local or in the cloud (InfluxDB Cloud); with two output sections the data go to both.
2. Replace `domoraz` in the topics if your MQTT base is different.
3. Define `INFLUX_TOKEN`, `MQTT_USER` and `MQTT_PASSWORD` in the environment of Telegraf
   (`/etc/default/telegraf` with the Debian package).
4. Copy the file to `/etc/telegraf/telegraf.conf` and restart Telegraf.

## Example

The temperatures of all the rooms in the last day:

```
from(bucket: "domoraz")
  |> range(start: -1d)
  |> filter(fn: (r) => r._measurement == "sensor" and r.sub == "env" and r._field == "T")
```
