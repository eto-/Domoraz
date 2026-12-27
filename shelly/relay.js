let TOPIC = "shelly/bed/sensor/relay/"; // shelly/<unit>/sensor/<sensor>/
let PERIOD = 600000; // ms

function pub() {
  let s = Shelly.getComponentStatus("switch", 0);
  MQTT.publish(TOPIC + "On", s.output ? "1" : "0", 0, true);
  MQTT.publish(TOPIC + "T", JSON.stringify(s.temperature.tC), 0, true);
}

Timer.set(PERIOD, true, pub);

Shelly.addStatusHandler(function (ev) {
  if (ev.component === "switch:0" && ev.delta.output !== undefined) pub();
});

pub();
