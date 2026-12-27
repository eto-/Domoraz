#ifndef EEPROM_H
#define EEPROM_H
#include <EEPROM.h>
#include <vector>
#include <string>

#define EEPROM_SIZE 10
class eeprom {
  public:
    eeprom(uint8_t size = EEPROM_SIZE): _size{size}, _frame(size + 2) {}
    void begin(int16_t key, const std::vector<int16_t>& defaults);
    int16_t get(uint8_t index);
    void set(uint8_t index, int16_t value);
    void sync();
    std::string status();
  private:
    uint8_t _size;
    std::vector<int16_t> _frame;
};

#endif
