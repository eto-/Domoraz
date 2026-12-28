# Methane sensor

A shield for the Wemos D1 mini, used by the `kitchen` node (see [`examples/`](../../examples/README.md)):
it measures methane, sounds a local buzzer in case of a gas leak, and has a connector for a DHT22.
The alarm runs on the board and keeps working if WiFi or the MQTT broker are lost. At power on, however,
the node waits for the WiFi connection before starting: until then there is no alarm.

**It does not replace a certified gas detector.**

<img src="methane.png" width="320" alt="3D view of the methane sensor board">

| File | Content |
|---|---|
| [`schematics.pdf`](schematics.pdf) | schematics |
| [`bom.csv`](bom.csv) | bill of materials |
| [`gerber.zip`](gerber.zip) | gerber and drill files: two layers, 26 x 34 mm |

The board is designed with [LibrePCB](https://librepcb.org/).

## How it works

The sensor is a Figaro TGS2611-E00, with a filter against alcohol and other vapors. Its resistance
`Rs` decreases with methane: it forms a divider with R1 from 5 V, buffered by U1 and read on A0.
The buzzer is driven at 2 kHz through Q1. Sensor and buzzer have separate filters on the 5 V,
to keep the noise of the buzzer out of the measurement.

| Pin | Function |
|---|---|
| A0 | methane sensor (0 to 3.3 V) |
| D7 | buzzer |
| D6 | DHT22, through JP1 |

## Assembly

1. The D1 mini goes below the board: the notch in the corner must match the one of the D1 mini.
2. JP1 is open: bridge it with solder to connect the DHT22 to D6.
3. The slot keeps the heat of the board away from the DHT22. Mount the board vertically, with the
   DHT22 at the bottom, since the methane sensor is heated.

## Threshold

The buzzer sounds when `Rs` goes below a threshold, and for 20 s after that. The threshold is
set in Ohm and stored on the node:

```
mosquitto_pub -h <broker> -u <user> -P <password> -t <base>/kitchen/cmd/threshold -m <Ohm>
```

**Until it is set, the alarm is disabled.** There is no value good for all the boards: at 5000 ppm
of methane (10% of the lower explosive limit) `Rs` can be anywhere from 0.68 to 6.8 kOhm, depending
on the sensor. Each board has to be calibrated:

1. leave it powered for some days, for the sensor to stabilize;
2. read `Rs` in clean air, on `<base>/kitchen/sensor/methane/Rs`;
3. read `Rs` with a calibration gas of known concentration, and set the threshold accordingly.

At power on the buzzer beeps for 0.1 s, which also tests it.
