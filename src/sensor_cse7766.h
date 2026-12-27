#ifndef SENSOR_CSE7766_H
#define SENSOR_CSE7766_H
#include <array>
#include <string>
#include "sensor.h"

// CSE7766 power meter (Sonoff S60): read only, 4800 baud 8E1, one 24 byte frame every ~50 ms
class CSE7766_sensor: public sensor {
  public:
    CSE7766_sensor(const char* n, uint16_t refresh, uint8_t rx_pin = 7);
    virtual ~CSE7766_sensor () {}

    virtual void begin ();
    virtual void loop ();

    void alarm(float threshold) { _thr = threshold; }   // W, over it for 3 frames (~150 ms) sets the alarm
    bool alarm() const { return _alarm; }
    void reset_alarm() { _alarm = false; }
    void reset_values();                               // drop the running second and restart the I and W IIR

    std::string status() const;
  private:
    void _frame ();
    void _calibration ();
    float _cal (uint8_t i, float x) const;

    uint8_t _rx_pin;
    std::array<uint8_t, 24> _buf;
    uint8_t _n = 0;

    float _factor = 1;
    std::array<double, 18> _c;   // [a, b, c] for I, V, P below 300 W, then from 300 W on
    bool _calibrated = false;

    float _sum[3] = { 0, 0, 0 };
    uint16_t _count = 0;
    uint32_t _frames = 0, _errors = 0;

    float _thr = -1;
    uint8_t _over = 0;
    bool _alarm = false;
};

#endif
