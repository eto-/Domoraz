#ifdef ESP32
#include "sensor_cse7766.h"
#include <cstdlib>
#include <nvs.h>
#include <driver/gpio.h>
#include <soc/soc.h>
#if CONFIG_IDF_TARGET_ESP32C3
#include <soc/usb_serial_jtag_reg.h>
#endif
#include "fixes.h"


CSE7766_sensor::CSE7766_sensor(const char* name, uint16_t refresh, uint8_t rx_pin): sensor(name, refresh), _rx_pin{rx_pin} {
  for (uint8_t i = 0; i < _c.size(); i++) _c[i] = (i % 3 == 1) ? 1e6 : 0;   // a = c = 0, b = 1e6: no correction
}

void CSE7766_sensor::begin () {
  _calibration();

  Serial1.begin(4800, SERIAL_8E1, _rx_pin, -1);

  _m.resize(4);
  _m[0].property = "V";
  _m[1].property = "I";
  _m[2].property = "W";
  _m[3].property = "Alarm";
  _m[0].unit = " V";
  _m[1].unit = " A";
  _m[2].unit = " W";
  _m[3].unit = "Active";
  _m[1].digits = 3;

  _dt.restart();
}

void CSE7766_sensor::loop () {
  while (Serial1.available()) {
    uint8_t b = Serial1.read();
    if (_n == 0 && b != 0x55 && b != 0xAA && (b & 0xF0) != 0xF0) continue;
    if (_n == 1 && b != 0x5A) { _n = 0; continue; }
    _buf[_n++] = b;
    if (_n == _buf.size()) {
      _frame();
      _n = 0;
    }
  }

  if (_dt.isExpired()) {
    _dt.repeat();
    if (_count) {
      for (uint8_t i = 0; i < 3; i++) {
        _m[i].value = _sum[i] / _count;
        _m[i].updated = true;
        _sum[i] = 0;
      }
      _count = 0;
    }
    _m[3].value.assign(_alarm);
    _m[3].updated = true;
  }
}

void CSE7766_sensor::reset_values () {
  for (uint8_t i = 0; i < 3; i++) _sum[i] = 0;
  _count = 0;
  _dt.restart();
  _m[1].value.reset();
  _m[2].value.reset();
}

// the stock firmware correction: coefficients in mA, mV and mW, a*x^2/1e7 + b*x/1e6 + c/1e6
float CSE7766_sensor::_cal (uint8_t i, float x) const {
  return _c[i] * 1e-4 * x * x + _c[i + 1] / 1e6 * x + _c[i + 2] / 1e9;
}

#define FRAME_ERROR() do { _errors++; return; } while (0)

void CSE7766_sensor::_frame () {
  _frames++;

  uint8_t sum = 0;
  for (uint8_t i = 2; i < 23; i++) sum += _buf[i];
  if (sum != _buf[23]) FRAME_ERROR();

  uint8_t h = _buf[0];
  if (h == 0xAA) FRAME_ERROR();                           // chip not calibrated
  bool p_overflow = false;
  if ((h & 0xF0) == 0xF0) {
    if (h & 0x0D) FRAME_ERROR();                          // voltage/current cycle out of range or coefficients lost
    p_overflow = h & 0x02;                              // power cycle out of range: no load
  }

  auto u24 = [this](uint8_t i) { return (uint32_t(_buf[i]) << 16) | (uint32_t(_buf[i + 1]) << 8) | _buf[i + 2]; };
  uint8_t adj = _buf[20];
  uint32_t v_cycle = u24(5), i_cycle = u24(11), p_cycle = u24(17);

  float v = ((adj & 0x40) && v_cycle) ? float(u24(2)) / v_cycle : 0;
  float p = (!p_overflow && (adj & 0x10) && p_cycle) ? float(u24(14)) / p_cycle : 0;
  float i = ((adj & 0x20) && i_cycle && p > 0) ? float(u24(8)) / i_cycle : 0;

  v *= _factor;
  p *= _factor;
  uint8_t s = (p < 300) ? 0 : 9;
  float w = _cal(s + 6, p);

  if (_thr > 0 && w > _thr) {
    if (_over < 3) _over++;
    if (_over == 3) _alarm = true;
  } else _over = 0;

  _sum[0] += _cal(s + 3, v);
  _sum[1] += _cal(s, i);
  _sum[2] += (w < 0) ? 0 : w;
  _count++;
}

void CSE7766_sensor::_calibration () {
#if CONFIG_IDF_TARGET_ESP32C3
  // board variant as the stock firmware reads it: voltage and power * 1.02 unless GPIO6, 10 and 19 are all high;
  // GPIO19 is USB D+, so the internal USB is detached from its pads first (no USB log from here on)
  CLEAR_PERI_REG_MASK(USB_SERIAL_JTAG_CONF0_REG, USB_SERIAL_JTAG_USB_PAD_ENABLE);
  const gpio_num_t pins[] = { GPIO_NUM_6, GPIO_NUM_10, GPIO_NUM_19 };
  for (gpio_num_t pin : pins) {
    gpio_reset_pin(pin);
    gpio_set_direction(pin, GPIO_MODE_INPUT);
    gpio_set_pull_mode(pin, GPIO_PULLUP_ONLY);
  }
  delayMicroseconds(100);
  bool high = true;
  for (gpio_num_t pin : pins) if (gpio_get_level(pin) == 0) high = false;
  _factor = high ? 1.F : 1.02F;
#endif

  // factory calibration left by the stock firmware: NVS namespace user_unusual, blob "content" (JSON),
  // field calib_coefficient0 = "1,1,[9 numbers],[9 numbers]"
  std::string content;
  nvs_handle_t handle;
  if (nvs_open("user_unusual", NVS_READONLY, &handle) == ESP_OK) {
    size_t length = 0;
    if (nvs_get_blob(handle, "content", nullptr, &length) == ESP_OK && length > 0) {
      content.resize(length);
      if (nvs_get_blob(handle, "content", &content[0], &length) != ESP_OK) content.clear();
    }
    nvs_close(handle);
  }

  const std::string key = "\"calib_coefficient0\":\"";
  size_t start = content.find(key);
  if (start == std::string::npos) return;
  start += key.size();
  size_t end = content.find('"', start);
  std::string text = content.substr(start, (end == std::string::npos) ? std::string::npos : end - start);

  double v[20];
  uint8_t n = 0;
  const char* p = text.c_str();
  while (*p && n < 20) {
    if (*p == ',' || *p == '[' || *p == ']') { p++; continue; }
    char* next;
    double x = strtod(p, &next);
    if (next == p) break;
    v[n++] = x;
    p = next;
  }
  if (n != 20) return;
  for (uint8_t i = 0; i < _c.size(); i++) _c[i] = v[i + 2];
  _calibrated = true;
}

std::string CSE7766_sensor::status() const {
  return "factor " + std::string(String(_factor, 2).c_str()) + ", calibration " + (_calibrated ? "stock NVS" : "missing") +
    ", frames " + std::to_string(_frames) + ", errors " + std::to_string(_errors);
}

#endif
