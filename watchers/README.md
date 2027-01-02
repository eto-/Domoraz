# Watchers

Ruby daemons which supervise the system over MQTT, send the notifications and run the scripts.

| File | Function |
|---|---|
| `watchdog.rb` | notifies when a topic is silent or a value is out of limits |
| `camera.rb` | alarm from Reolink cameras, armed by presence or by command |
| `script.rb` | runs JavaScript scripts received over MQTT |
| `common.rb` | shared code: configuration, MQTT, notifications |
| `watcher@.service` | systemd unit, one instance for each daemon |

Notifications go to Telegram, the urgent ones also to Pushover, which can sound with the phone
in silent mode. The daemons exit when their code or configuration changes, and systemd
restarts them.

## Configuration

The daemons read the same JSON file (`config*.json` is ignored by git):

```json
{
  "mqtt_server": "mqtt://user:password@localhost",
  "mqtt_prefix": "domoraz",
  "telegram": { "enabled": true, "token": "...", "chat_id": "..." },
  "pushover": { "enabled": false, "token": "...", "user": "..." },

  "watchdog": {
    "devices": [
      { "name": "lounge", "enabled": true, "monitor": [
        { "key": "ping", "timeout": 300 },
        { "key": "env/T", "operator": ">", "limit": 10 } ] }
    ]
  },

  "dnsmasq_leases": "/var/lib/misc/dnsmasq.leases",
  "arm": { "enabled": true, "away_after": "SECONDS", "phones": { "aa:bb:cc:dd:ee:ff": "alice" } },
  "camera": {
    "snapshots": "snapshots",
    "camera_timeout": "SECONDS", "email_timeout": "SECONDS", "email_emergency": "SECONDS", "alarm_delay": "SECONDS",
    "cameras": { "door": { "enabled": true, "alarm": true } }
  },

  "script": { "mqtt_path": ["domoraz/#", "shelly/#"] }
}
```

## watchdog.rb

Each entry of `monitor` checks the topics which contain the device `name` followed by `key`:

1. with `timeout` (seconds), it notifies when nothing arrives for longer than that;
2. with `operator` and `limit`, it notifies when the value does not satisfy the condition;
3. with all of them, it notifies when the condition is not satisfied for longer than `timeout`.

A device with `"emergency": true` uses also Pushover. A group of checks shared by more devices can be
written once in `includes` and recalled with `include`. By default it listens to everything under
`mqtt_prefix`; `mqtt_path` in the `watchdog` section replaces it with a list of topics.
With `heartbeat` (`enabled`, `url`, `period`) it calls periodically a URL, so that an external
service can tell when the watchdog itself is down.

## camera.rb

The cameras send their emails to the daemon, which is a minimal SMTP server (port 2525, without
authentication: only for the local network). Each camera is recognized from its name in dnsmasq,
which must be the one used in `cameras`. It must send an email for each detection, with the
picture, and also a periodic one: the daemon notifies when a camera does not answer to ping or
its emails stop.

The alarm mode is set on `<prefix>/alarm/cmd/mode`:

| Mode | Function |
|---|---|
| `auto` | armed when none of the `phones` is on the network |
| `arm` | always armed |
| `disarm` | never armed, with a reminder when nobody is home |
| `off` | never armed |

The state is published on `<prefix>/alarm/mode`, `armed` and `presence`. The presence comes from
the DHCP leases of dnsmasq, whose lease time must be the same as `lease_time` in the `arm` section
(300 s by default).

## script.rb

Automations which involve more devices, or too tedious for the firmware, can be written as small
scripts in JavaScript. They are sent over MQTT and the daemon saves them in `scripts/`, so they
start again with it. The commands are under `<prefix>/script/cmd/`:

| Command | Function |
|---|---|
| `put/<name>` | saves and starts the script in the payload, replacing the old version |
| `get/<name>` | publishes the source on `<prefix>/script/source/<name>` |
| `stop/<name>`, `start/<name>` | a stopped script stays so also after a restart |
| `delete/<name>` | stops and removes the script |
| `refresh` | publishes the state now |

The state of all the scripts is published every 10 minutes in a single message on
`<prefix>/script/state`; errors and `print` go to `<prefix>/script/log`. An error stops only the
script which made it, with a notification.

A script can use only the functions in this table, besides the JavaScript language: it has no
access to files, network or shell.

| Function | |
|---|---|
| `MQTT.subscribe(topic, callback)`, `MQTT.unsubscribe(topic)` | as in Shelly scripts |
| `MQTT.publish(topic, message, qos, retain)` | as in Shelly scripts, always with QoS 0 |
| `Timer.set(ms, repeat, callback)`, `Timer.clear(id)` | as in Shelly scripts, with a resolution of 0.1 s |
| `value(topic)` | last value received, `null` if none |
| `age(topic)` | seconds since then, `Infinity` if unknown |
| `status(text)` | text shown in the state, next to the name of the script |
| `print(...)` | writes in the log |
| `notify(text)` | sends a notification |

In the `script` section `mqtt_path` is the list of topics which the scripts can receive (by default
everything under `mqtt_prefix`), `timeout` the maximum duration of each callback (200 ms) and
`mqtt_server` an optional separate account, to limit the scripts with the ACLs of the broker.

`scripts/water.js`, included as an example, waters the garden with one valve at a time, with a pause
after each one to refill the tank. It starts with the daemon and waits for the minutes of each valve:

```
mosquitto_pub -t domoraz/water/cmd/run -m 10
```

## Installation

It needs Ruby with the `mqtt` gem, and `quickjs` for `script.rb`. Clone the repository in the home of the user that runs the watchers, then:

```
gem install mqtt quickjs
systemctl --user link ~/Domoraz/watchers/watcher@.service
systemctl --user enable --now watcher@watchdog watcher@camera watcher@script
sudo loginctl enable-linger $USER
```
