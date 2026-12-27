let TOPIC = "shelly/fridge/sensor/plug/"; // shelly/<unit>/sensor/<sensor>/
let PERIOD = 60000; // ms

function pub() {
  let s = Shelly.getComponentStatus("pm1", 0);
  MQTT.publish(TOPIC + "V", JSON.stringify(s.voltage), 0, true);
  MQTT.publish(TOPIC + "I", JSON.stringify(s.current), 0, true);
  MQTT.publish(TOPIC + "W", JSON.stringify(s.apower), 0, true);
}

Timer.set(PERIOD, true, pub);
pub();
