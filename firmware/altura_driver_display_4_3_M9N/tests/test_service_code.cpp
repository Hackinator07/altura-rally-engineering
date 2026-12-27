/* service_code.h, run on the PC as it stands, against a settings store that really stores.
     g++ -std=gnu++17 -I tests/svc_host -I . tests/test_service_code.cpp -o /tmp/t && /tmp/t
   Added v1.7.0-35-M9N / v1.2.0-43-M9N. Exit status is the number of failed checks. */
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
#include <string>
static uint32_t now_ms = 1000;
static uint32_t millis() { return now_ms; }
static std::string out;
struct { void println(const char *s) { out += s; out += "\n"; }
  void printf(const char *f, ...) { char b[200]; va_list a; va_start(a, f); vsnprintf(b, sizeof b, f, a); va_end(a); out += b; } } Serial;
#include "service_code.h"

static int bad = 0, n = 0;
#define CK(c) do { n++; if (!(c)) { bad++; printf("FAIL line %d: %s\n", __LINE__, #c); } } while (0)
static void reboot() { svcCode[0] = 0; svcWrong = 0; svcWaiting = false; now_ms = 500; svcBegin(); }
static std::string say(const char *a) { out.clear(); svcSerial(a, "ALTURA-CB81"); return out; }

int main() {
  reboot();
  CK(!svcIsSet()); CK(svcTry("123456") == SVC_NONE); CK(svcWaitLeftS() == 0);
  CK(say("?") == "[SVC] unit ALTURA-CB81 code none\n");
  CK(!svcStore("12345")); CK(!svcStore("1234567")); CK(!svcStore("12a456")); CK(!svcStore("")); CK(!svcStore(nullptr));
  CK(say("12345").find("expected") != std::string::npos); CK(!svcIsSet());
  CK(say("482915") == "[SVC] stored\n"); CK(svcIsSet());
  CK(say("?") == "[SVC] unit ALTURA-CB81 code set\n");
  CK(!svcStore("111111")); /* a unit that has a code never takes another */
  reboot(); CK(svcIsSet()); CK(svcTry("482915") == SVC_OK);
  /* a short entry costs nothing */
  CK(svcTry("48291") == SVC_BAD); CK(svcTriesLeft() == 3);
  /* two wrong, then right, clears the count */
  CK(svcTry("000000") == SVC_WRONG); CK(svcTriesLeft() == 2);
  CK(svcTry("482914") == SVC_WRONG); CK(svcTriesLeft() == 1);
  CK(svcTry("482915") == SVC_OK); CK(svcTriesLeft() == 3);
  /* every single-digit difference is noticed */
  for (int i = 0; i < 6; i++) { char c[7] = "482915"; c[i] = c[i] == '9' ? '0' : c[i] + 1; CK(svcTry(c) == SVC_WRONG); CK(svcTry("482915") == SVC_OK); }
  /* three wrong: five minutes, and the right code is refused meanwhile */
  for (int i = 0; i < 3; i++) CK(svcTry("000000") == SVC_WRONG);
  CK(svcTriesLeft() == 0); CK(svcWaitLeftS() == 300); CK(svcTry("482915") == SVC_LOCKED);
  CK(say("482915") == "[SVC] waiting 300 s\n");
  now_ms += 299999; CK(svcWaitLeftS() == 1); CK(svcTry("482915") == SVC_LOCKED);
  now_ms += 1; CK(svcWaitLeftS() == 0); CK(svcTriesLeft() == 3); CK(svcTry("482915") == SVC_OK);
  /* switching off does not save a try */
  svcTry("000000"); reboot(); CK(svcTriesLeft() == 2);
  svcTry("000000"); reboot(); CK(svcTriesLeft() == 1);
  svcTry("000000"); now_ms += 100000; reboot();
  CK(svcWaitLeftS() == 300); CK(svcTry("482915") == SVC_LOCKED); /* and the wait starts again */
  now_ms += 300000; CK(svcTry("482915") == SVC_OK); reboot(); CK(svcTriesLeft() == 3);
  /* the clock passing 2^32 ms during the wait */
  now_ms = 0xFFFFFFFFu - 1000u; for (int i = 0; i < 3; i++) svcTry("000000");
  now_ms += 2000; CK(svcWaitLeftS() == 298); now_ms += 298000; CK(svcTry("482915") == SVC_OK);
  /* USB answers, under the same three tries */
  CK(say("482915") == "[SVC] match\n"); CK(say("111111") == "[SVC] different\n"); CK(svcTriesLeft() == 2);
  CK(say("482915") == "[SVC] match\n");
  /* nothing said over USB ever holds the code */
  for (const char *a : { "?", "111111", "482915", "x", "" }) CK(say(a).find("482915") == std::string::npos);
  /* damaged store: treated as no code */
  svcPrefs.putString("code", "48x915"); reboot(); CK(!svcIsSet());
  /* write that does not stick */
  Preferences::broken = true; CK(say("482915") == "[SVC] store failed\n"); CK(!svcIsSet()); Preferences::broken = false;
  printf("%d checks, %d failed\n", n, bad);
  return bad;
}
