#include <eeprom.h>

void eeprom::begin(int16_t key, const std::vector<int16_t>& defaults) {
  EEPROM.begin((_size + 2) * sizeof(uint16_t));
  
  std::vector<int16_t> tmp(_size + 2);
  for (uint8_t i = 0; i < _size + 2; i++)
    tmp[i] = (int16_t(EEPROM.read(2 * i)) << 8) + EEPROM.read(2 * i + 1);

  if (tmp[0] == key && tmp[_size + 2 - 1] == key) _frame = tmp;
  else {
    _frame[0] = _frame[_size + 2 - 1] = key;
    for (uint8_t i = 0; i < _size; i++) _frame[i + 1] = (i < defaults.size()) ? defaults[i] : 0;
    sync();
  }
}

int16_t eeprom::get(uint8_t index) {
  if (index < _size) return _frame[index + 1];
  return -1;
}

void eeprom::set(uint8_t index, int16_t value) {
  if (index < _size) _frame[index + 1] = value;
}

void eeprom::sync() {
  for (uint8_t i = 0; i < _size + 2; i++) {
    EEPROM.write(2 * i, (_frame[i] >> 8) & 0xFF);
    EEPROM.write(2 * i + 1, _frame[i] & 0xFF);
  }

  EEPROM.commit();
}

std::string eeprom::status() {
  std::string tmp = "eeprom =";
  for (uint8_t i = 0; i < _size + 2; i++)
    tmp += " " + std::to_string((int16_t(EEPROM.read(2 * i)) << 8) + EEPROM.read(2 * i + 1));
  tmp += "\nframe =";
  for (uint8_t i = 0; i < _size + 2; i++)
    tmp += " " + std::to_string(_frame[i]);

  return tmp;
}
  
