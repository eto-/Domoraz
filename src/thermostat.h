#ifndef THERMOSTAT_H
#define THERMOSTAT_H
#include <AsyncDelay.h>
#include <string>
#include <array>
#include "localtime.h"

#ifndef MAX_PROGRAMS
#define MAX_PROGRAMS 200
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
      bool enabled;
      int8_t program_group;
      uint8_t wday;
      uint8_t start_h, start_m;
      uint8_t stop_h, stop_m;
    };
    void program(entry& e) { _programs[_n_programs++] = e; }
    void program_week(float t, int8_t group, uint8_t start_hm[2], uint8_t stop_hm[2], bool weekend);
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
    int16_t _n_programs;
};

#endif
