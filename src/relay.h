#ifndef RELAY_H
#define RELAY_H
#include "sensor.h"

// a relay output, published as a sensor with one measure: On (no IIR)
class relay: public sensor {
  public:
    relay(const char* n, uint16_t refresh, uint8_t pin);
    virtual ~relay () {}

    virtual void begin ();
    virtual void loop ();

    void on(bool);
    bool on() const { return _on; }
  private:
    uint8_t _pin;
    bool _on = false;
};

#endif
