#ifndef VALVES_H
#define VALVES_H
#include <array>
#include <string>
#include "localtime.h"

#ifndef MAX_PROGRAMS
#define MAX_PROGRAMS 300
#endif

#ifndef MAX_PORTS
#define MAX_PORTS 4
#endif

#ifndef MAX_FORCE_MINUTES
#define MAX_FORCE_MINUTES 15
#endif

class valves {
  public:
    valves (const uint8_t* pins, uint8_t n_ports);
    void begin ();
    void loop () {}

    void schedule (localtime::tm* tm);

    bool running(uint8_t port_id) const { return (port_id < _n_ports) ? _ports[port_id].running : false; }

    void force(uint8_t port_id, bool);
    bool force(uint8_t port_id) const { return (port_id < _n_ports) ? _ports[port_id].forced : false; }

    void enable(uint8_t port_id, bool);
    bool enable(uint8_t port_id) const { return (port_id < _n_ports) ? _ports[port_id].enabled : false; }
    void disable(bool);
    bool disable() const { return _disabled; }


    struct entry {
      uint8_t port;
      bool enabled, running;
      int8_t program_group;
      uint8_t wday;
      uint8_t start_h, start_m;
      uint8_t stop_h, stop_m;
    };
    void program(entry& e);
    void program_week(uint8_t port_id, int8_t group, uint8_t start_hm[2], uint8_t delay_minutes, uint8_t duration_minutes, uint8_t modulo = 1);
    void wipe();
    
    void program_group(int8_t group) { _program_group = group; }
    int8_t program_group() const { return _program_group; }

    std::string status() const;
    std::string dump() const;
    std::string active_programs() const;
    std::string program_dsc(int8_t id) const;
  private:
    struct port {
      uint8_t pin;
      bool enabled, running;
      uint8_t forced; // minutes left
      port(): pin(0), enabled(true), running(false), forced(0) {}
    };
    std::array<port, MAX_PORTS> _ports;
    uint8_t _n_ports;
    bool _disabled;

    std::array<entry, MAX_PROGRAMS> _programs;
    int16_t _n_programs;
    int8_t _program_group;
    bool _check_t (localtime::tm* tm, int i);

    std::string _port_dsc(int8_t id) const;
};

#endif
