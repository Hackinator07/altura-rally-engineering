#pragma once
/* Host stub: every get returns the default, every put is dropped. */
#include "Arduino.h"
class Preferences {
public:
  bool begin(const char *, bool = false) { return true; }
  void end() {}
  bool clear() { return true; }
  bool remove(const char *) { return true; }
  size_t putUChar(const char *, uint8_t) { return 1; }
  size_t putUInt(const char *, uint32_t) { return 4; }
  size_t putULong(const char *, uint32_t) { return 4; }
  size_t putFloat(const char *, float) { return 4; }
  size_t putBool(const char *, bool) { return 1; }
  uint8_t getUChar(const char *, uint8_t d = 0) { return d; }
  uint32_t getUInt(const char *, uint32_t d = 0) { return d; }
  uint32_t getULong(const char *, uint32_t d = 0) { return d; }
  float getFloat(const char *, float d = 0) { return d; }
  bool getBool(const char *, bool d = false) { return d; }
  bool isKey(const char *) { return false; }
  size_t putString(const char *, const char *) { return 1; } /* v1.2.0-43-M9N — service_code.h */
  size_t getString(const char *, char *buf, size_t n) { if (n) buf[0] = 0; return 0; }
};
