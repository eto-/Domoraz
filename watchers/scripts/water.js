// Waters with all the valves of garden, one after the other: each one is open for x minutes,
// then closed for 2x minutes to refill the tank.
// domoraz/water/cmd/run: x in minutes, 0 to stop

let ORDER = [2, 3, 0, 1]; // back sides, back central, front, flowers
let MAX = 15; // minutes, garden closes a forced valve after this time
let MINUTE = 60000; // ms

let queue = [], current = null, x = 0, timer = null;

function force(ch, on) {
  MQTT.publish("domoraz/garden/cmd/force", ch + (on ? " 1" : " 0"));
}

function progress() {
  return (ORDER.length - queue.length) + "/" + ORDER.length;
}

function open() {
  current = queue.shift();
  force(current, true);
  status("valve " + current + " open, " + progress());
  timer = Timer.set(x * MINUTE, false, close);
}

function close() {
  timer = null;
  if (current !== null) force(current, false);
  current = null;
  if (queue.length) {
    status("refill, " + progress());
    timer = Timer.set(2 * x * MINUTE, false, open);
  } else status("idle");
}

MQTT.subscribe("domoraz/water/cmd/run", function(topic, message) {
  let m = Number(message);
  if (message === "" || !(m >= 0 && m <= MAX)) return print("bad duration " + message);
  if (timer !== null) Timer.clear(timer);
  queue = [];
  close();
  if (m > 0) {
    x = m;
    queue = ORDER.slice();
    open();
  }
});

status("idle");
