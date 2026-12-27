# Shelly integration

Shelly devices keep their own firmware, since they do not depend on any cloud service and can be
used locally. A script running on the device publishes the measurements
on `shelly/<unit>/sensor/<sensor>/<quantity>`, with the same quantities used by domoraz.

| Script | Devices | Publishes |
|---|---|---|
| `relay.js` | with a relay (tested on Shelly 1 Mini Gen3) | `On` and `T` (temperature of the device), every 10 minutes and when the relay switches |
| `meter.js` | with a power meter (tested on Shelly PM Mini Gen3) | `V`, `I` (A) and `W`, every minute |

The messages are retained, so that the last state is available as soon as a client connects.

## Setup

1. In the web page of the device enable MQTT, with the address and the credentials of the broker,
   and set the prefix to `shelly/<unit>`. The Shelly cloud is not needed and can be disabled.
2. Create a new script, paste the content of the file and change the unit in `TOPIC`.
3. Start it and enable its execution at startup.

## Commands

The relay is controlled with the native topic of the device:

```
mosquitto_pub -h <broker> -u <user> -P <password> -t shelly/<unit>/command/switch:0 -m on
```

The payload is `on`, `off` or `toggle`.
