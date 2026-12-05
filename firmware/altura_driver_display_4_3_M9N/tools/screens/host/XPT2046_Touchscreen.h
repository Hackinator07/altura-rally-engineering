#pragma once
#include "Arduino.h"
#include "SPI.h"
struct TS_Point { int16_t x = 0, y = 0, z = 0; };
class XPT2046_Touchscreen {
public:
  XPT2046_Touchscreen(uint8_t, uint8_t = 255) {}
  bool begin(SPIClass &) { return true; }
  void setRotation(uint8_t) {}
  bool touched() { return false; }
  TS_Point getPoint() { return TS_Point(); }
};
