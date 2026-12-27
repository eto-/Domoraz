#ifndef OTA_H
#define OTA_H

class ota {
  public:
    ota(const char* name, const char* pwd);
    void begin();
    void loop();
    static void reset();
};

#endif
