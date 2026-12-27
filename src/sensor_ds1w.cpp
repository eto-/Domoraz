#include "sensor_ds1w.h"
#include "fixes.h"

#include <OneWire.h>
#include <DallasTemperature.h>

class DS1W_bus {
  public:
    DS1W_bus(uint8_t pin): _wire(pin), _sensors(&_wire), _inited{false} {};
    void init ();
    void request ();
    void read ();
    
    int n_sensors() { return _n_sensors; }
    float t(uint8_t id) { return _values[id]; }
    String serial(uint8_t id) { return DS1W_sensor::serial2str(_serials[id]); }

    int8_t id(DS1W_sensor::serial_t t);
  private:
    OneWire _wire;
    DallasTemperature _sensors;
    std::array<DS1W_sensor::serial_t, MAX_SENSORS> _serials;
    std::array<float, MAX_SENSORS> _values;
    uint8_t _n_sensors;

    bool _converting, _inited;
    float _t, _rh;
};

void DS1W_bus::init() {
  if (_inited) return;
  _inited = true;
  _converting = false;
  
  _sensors.begin();
  _sensors.setWaitForConversion(false);

  _n_sensors = 0;
  for (uint8_t j = 0; j < MAX_SENSORS; j++) {
    if (_sensors.getAddress(_serials[_n_sensors].data(), j)) {
#ifdef DEBUG
      Serial.print("Found device id ");
      Serial.println(DS1W_sensor::serial2str(_serials[_n_sensors]));
#endif
      _n_sensors ++;
    }
  }

#ifdef DEBUG
  Serial.print("Found ");
  Serial.print(_n_sensors);
  Serial.println(" sensors");
#endif

  _sensors.requestTemperatures();
}

int8_t DS1W_bus::id (DS1W_sensor::serial_t d) {
  for (uint8_t i = 0; i < _n_sensors; i++)
    if (d == _serials[i]) return i;
  
  return -1;
}

void DS1W_bus::request() {
  _sensors.requestTemperatures();
  _converting = true;
}

void DS1W_bus::read() {
  if (_converting && _sensors.isConversionComplete()) {
    for (uint8_t j = 0; j < _n_sensors; j++)
      _values[j] = _sensors.getTempC(_serials[j].data());
    _converting = false;
  }
}


DS1W_bus * DS1W_sensor::_bus = 0;
int8_t DS1W_sensor::_first = -1;
DS1W_sensor::DS1W_sensor(const char* n, uint16_t r, uint8_t pin, serial_t ser): sensor(n, r), _s(ser) {
  if (!_bus) _bus = new DS1W_bus(pin);
}

void DS1W_sensor::begin () {
  _bus->init();
  if (_s != serial_t{ 0, }) { 
    _id = _bus->id(_s);
    if (_first < 0) _first = _id;
  } else {
    _id = ++_first;
  }

  _m.resize(1);
  _m[0].property = "T";
  _m[0].unit = " °C";
}

void DS1W_sensor::loop () {
  if (_id < 0) return;

  if (_first == _id) _bus->read();

  if (_dt.isExpired()) {
    _dt.restart();
    _m[0].value = _bus->t(_id);
    _m[0].updated = true;
    if (_first == _id) _bus->request();
  }
}

String DS1W_sensor::serial2str (serial_t d) {
  String r("0x");
  for (uint8_t i = 0; i < 8; i++) {
    if (d[i] < 16) r += "0";
    r += String(d[i], HEX);
  }
  return r;
}

std::string DS1W_sensor::ids() {
  std::string r;
  for (int i=0; i < _bus->n_sensors(); ++i) {
   if (i > 0) r += " "; 
   r += _bus->serial(i).c_str();
  }

  return r;
}
