#ifndef TIMER_H
#define TIMER_H
#include <array>
#include <functional>
#include <string>
#include "localtime.h"

#define TIMER_EVENTS 15

// weekly on/off events, Shelly like: an event is a time and an action, each day picks its events
class timer {
  public:
    typedef std::function<void(uint8_t channel, bool on)> action_t;

    void action (action_t a) { _action = a; }
    void check (localtime::tm* tm);         // every few seconds: each event fires once, in its minute

    struct entry {
      uint16_t minute;            // from midnight
      bool enabled;
      bool on;                    // else off
      uint8_t channel;            // 0..7
    };
    bool event(uint8_t id, const entry& e);      // id 1..15
    const entry& event(uint8_t id) const { return _events[id - 1]; }
    bool day(uint8_t wday, uint16_t events);     // wday 0..6, 0 = sunday; mask of events, bit 0 = event 1
    uint16_t day(uint8_t wday) const { return _days[wday]; }

    std::string programs() const;
  private:
    std::array<entry, TIMER_EVENTS> _events{};
    std::array<uint16_t, 7> _days{};
    uint32_t _last_mow = 0xFFFFFFFF;        // minute of the week already checked, in ram only
    action_t _action;
};

#endif
