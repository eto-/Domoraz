#ifndef S60_H
#define S60_H
#include <string>
#include "relay.h"
#include "sensor_cse7766.h"

// Sonoff iPlug S60 (S60TPF): power meter, relay, button and overload alarm
class S60_plug {
  public:
    S60_plug(const char* name, uint8_t relay_pin = 4, uint8_t button_pin = 9, uint8_t rx_pin = 7);

    // add meter() and outlet() to the pool, call pool.begin(), then begin()
    CSE7766_sensor& meter() { return _meter; }
    relay& outlet() { return _relay; }

    void begin (bool on);                 // relay state at power on
    void loop ();

    void on(bool);                        // manual switch: clears the alarm
    void scheduled(bool);                 // from a timer: does not switch on while the alarm is active
    bool on() const { return _relay.on(); }
    bool changed();                       // relay switched since the last call

    void alarm(float w) { _meter.alarm(w); }
    bool alarm() const { return _meter.alarm(); }

    std::string status() const;
  private:
    void _set (bool);

    CSE7766_sensor _meter;
    relay _relay;

    uint8_t _button;
    bool _pressed = false;
    uint32_t _pressed_ms = 0;

    bool _changed = false;
};

#endif
