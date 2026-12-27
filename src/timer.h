#ifndef TIMER_H
#define TIMER_H
#include <array>
#include <functional>
#include <string>
#include "localtime.h"
#include "eeprom.h"
#include "mqtt.h"

#define TIMER_EVENTS 15
#define TIMER_WORDS (TIMER_EVENTS + 7)      // eeprom words used from begin()'s base

// weekly on/off events, Shelly like: an event is a time and an action, each day picks its events
class timer {
  public:
    typedef std::function<void(uint8_t channel, bool on)> action_t;

    void begin (eeprom& e, uint8_t base);   // reads TIMER_WORDS words from base, writes them back after each change
    void register_callback (mqtt& m);       // cmd/timer/program, cmd/timer/enable, cmd/timer/day, answering on timer
    void action (action_t a) { _action = a; }
    void check (localtime::tm* tm);         // every few seconds: each event fires once, in its minute

    std::string program(const std::string& p);   // "<id> <hh:mm> <on|off> [channel]": defines and enables event id (1..15)
    std::string enable(const std::string& p);    // "<id> <0|1>"
    std::string day(const std::string& p);       // "<wday> <id>": adds event id to wday (0..6, 0 = sunday; -1 every day),
                                                 // -id removes it, 0 clears the day

    std::string programs() const;
  private:
    void _save ();

    // an event: bits 0-10 minute from midnight, 11 enabled, 12 on (else off), 13-15 channel
    std::array<uint16_t, TIMER_EVENTS> _events;
    std::array<uint16_t, 7> _days;          // mask of events, bit 0 = event 1
    uint32_t _last_mow = 0xFFFFFFFF;        // minute of the week already checked, in ram only
    eeprom* _e = nullptr;
    uint8_t _base = 0;
    action_t _action;
};

#endif
