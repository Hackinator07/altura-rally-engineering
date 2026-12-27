// A settings store for tests/test_service_code.cpp: keeps what is put, across a pretend restart.
#pragma once
#include <map>
#include <string>
#include <stdint.h>
#include <string.h>
struct Preferences {
  static inline std::map<std::string, std::string> s;
  static inline std::map<std::string, uint8_t> u;
  static inline bool broken = false;
  bool begin(const char *, bool) { return true; }
  size_t putString(const char *k, const char *v) { if (broken) return 0; s[k] = v; return strlen(v); }
  size_t getString(const char *k, char *b, size_t n) { auto i = s.find(k); if (i == s.end() || i->second.size() + 1 > n) return 0; strcpy(b, i->second.c_str()); return i->second.size() + 1; }
  size_t putUChar(const char *k, uint8_t v) { u[k] = v; return 1; }
  uint8_t getUChar(const char *k, uint8_t d) { auto i = u.find(k); return i == u.end() ? d : i->second; }
};
