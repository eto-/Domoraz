#ifndef THERMOSTAT_H
#define THERMOSTAT_H
#include <AsyncDelay.h>
#include <string>
#include <array>
#include "localtime.h"

#ifndef MAX_PROGRAMS
#define MAX_PROGRAMS 16
#endif

class thermostat {
  public:
    thermostat (uint8_t pin_on, uint8_t pin_off, uint8_t pin_led);
    void begin ();
    void loop ();
    
    void set_t(float v, localtime::tm* tm);

    void force(bool);
    bool force() const { return _forced; }
    void disable(bool);
    bool disable() const { return _disabled; }
    void start(bool);
    bool start() const { return _started; }
    void stop(bool);
    bool stop() const { return _stopped; }
    void hysteresis(float);
    float hysteresis() const { return _hysteresis; }
    void program_group(int8_t);
    int8_t program_group() const { return _program_group; }
    int8_t program_id() const { return _program_id; }
    int8_t next_id() const { return _next_id; }
    bool on() const { return _on; }


    std::string status();
    std::string current_program() const { return _program_dsc(_program_id); }
    std::string next_program() const { return _program_dsc(_next_id); }

    struct entry {
      float t;
      uint8_t program_groups;     // mask of groups, bit 0 = group 1; group 0 has no programs
      uint8_t wdays;              // mask of days, bit 0 = sunday; 0: empty program
      uint8_t start_h, start_m;
      uint8_t stop_h, stop_m;
    };
    bool program(uint8_t id, const entry& e);   // start and stop in the same day, stop up to 24:00
    const entry& program(uint8_t id) const { return _programs[id]; }
    void set_min(float m) { _min = m; }

  private:
    uint8_t _pin_on, _pin_off, _pin_led;
    int8_t _program_group, _program_id, _next_id;
    bool _on, _forced, _disabled, _started, _stopped;
    bool _strobe;
    float _hysteresis, _min;
    AsyncDelay _dt;
    
    void _set_on(bool);
    std::string _program_dsc(int8_t id) const;

    std::array<entry, MAX_PROGRAMS> _programs;
};

#endif
