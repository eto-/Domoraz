# Watchers

Ruby daemons which supervise the system over MQTT and send the notifications.

| File | Function |
|---|---|
| `watchdog.rb` | notifies when a topic is silent or a value is out of limits |
| `camera.rb` | alarm from Reolink cameras, armed by presence or by command |
| `common.rb` | shared code: configuration, MQTT, notifications |
| `watcher@.service` | systemd unit, one instance for each daemon |

Notifications go to Telegram, the urgent ones also to Pushover, which can sound with the phone
in silent mode. The daemons exit when their code or configuration changes, and systemd
restarts them.

## Configuration

Both daemons read the same JSON file (`config*.json` is ignored by git):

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
  }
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

## Installation

It needs Ruby with the `mqtt` gem. Clone the repository in the home of the user that runs the watchers, then:

```
gem install mqtt
systemctl --user link ~/Domoraz/watchers/watcher@.service
systemctl --user enable --now watcher@watchdog watcher@camera
sudo loginctl enable-linger $USER
```
