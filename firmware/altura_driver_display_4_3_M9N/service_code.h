// service_code.h — the six-digit battery service code. Added in v1.7.0-35-M9N and v1.2.0-43-M9N.
// The same file is in both sketches: change one, copy it to the other. tests/test_service_code.cpp
// runs it on the PC.
//
// The code is different for every unit. The first-flash tool makes it, records it in units.csv and
// sends it once over USB; it is never in this source, which is public, and is never printed or shown.
// It is kept in its own NVS namespace, "svc", so neither F RESET ("rally" / "dd43") nor REPLACE
// BATTERY ("usage") can clear it. It is stored as plain digits on purpose: a hash of six digits is
// undone in under a second, so it would only look safer. What this stops is an owner clearing the
// battery history by accident or out of curiosity. Somebody with a USB cable can read or erase the
// flash, or build other firmware, and nothing here claims otherwise.
//
// Three wrong codes start a five-minute wait. The count is written BEFORE the code is compared, so
// switching the unit off cannot save a try. The wait runs on millis(): a restart during it starts
// the five minutes again.
#pragma once
#include <Preferences.h>
#include <string.h>

#define SVC_DIGITS 6
#define SVC_TRIES 3
#define SVC_WAIT_MS 300000u

#define SVC_OK 0     /* right code; the count is cleared */
#define SVC_WRONG 1  /* wrong code; svcTriesLeft() says how many remain */
#define SVC_LOCKED 2 /* waiting; the code was not looked at */
#define SVC_NONE 3   /* this unit has no code yet */
#define SVC_BAD 4    /* not six digits; costs no try */

static Preferences svcPrefs;
static char svcCode[SVC_DIGITS + 1] = { 0 }; /* "" = none set */
static uint8_t svcWrong = 0;
static bool svcWaiting = false;
static uint32_t svcWaitFrom = 0;

static bool svcSixDigits(const char *s) {
  if (!s) return false;
  for (uint8_t i = 0; i < SVC_DIGITS; i++)
    if (s[i] < '0' || s[i] > '9') return false; /* also stops at an early end of string */
  return s[SVC_DIGITS] == 0;
}

static void svcBegin() {
  svcPrefs.begin("svc", false);
  char b[SVC_DIGITS + 2] = { 0 };
  svcPrefs.getString("code", b, sizeof b);
  if (svcSixDigits(b)) memcpy(svcCode, b, sizeof svcCode);
  else svcCode[0] = 0;
  svcWrong = svcPrefs.getUChar("wrong", 0);
  svcWaiting = svcWrong >= SVC_TRIES;
  svcWaitFrom = millis();
}

static bool svcIsSet() { return svcCode[0] != 0; }

/* Seconds left of the wait, rounded up; 0 = not waiting. Ends the wait when its time has passed. */
static uint32_t svcWaitLeftS() {
  if (!svcWaiting) return 0;
  uint32_t gone = millis() - svcWaitFrom;
  if (gone >= SVC_WAIT_MS) {
    svcWaiting = false;
    svcWrong = 0;
    svcPrefs.putUChar("wrong", 0);
    return 0;
  }
  return (SVC_WAIT_MS - gone + 999u) / 1000u;
}

static uint8_t svcTriesLeft() { return svcWrong >= SVC_TRIES ? 0 : (uint8_t)(SVC_TRIES - svcWrong); }

static uint8_t svcTry(const char *entered) {
  if (!svcIsSet()) return SVC_NONE;
  if (svcWaitLeftS()) return SVC_LOCKED;
  if (!svcSixDigits(entered)) return SVC_BAD;
  svcWrong++;
  svcPrefs.putUChar("wrong", svcWrong); /* before the compare: see the header */
  uint8_t diff = 0;
  for (uint8_t i = 0; i < SVC_DIGITS; i++) diff |= (uint8_t)(entered[i] ^ svcCode[i]);
  if (diff == 0) {
    svcWrong = 0;
    svcPrefs.putUChar("wrong", 0);
    return SVC_OK;
  }
  if (svcWrong >= SVC_TRIES) {
    svcWaiting = true;
    svcWaitFrom = millis();
  }
  return SVC_WRONG;
}

/* Only a unit that has no code accepts one. True when it was written and reads back. */
static bool svcStore(const char *code) {
  if (svcIsSet() || !svcSixDigits(code)) return false;
  svcPrefs.putString("code", code);
  char b[SVC_DIGITS + 2] = { 0 };
  svcPrefs.getString("code", b, sizeof b);
  if (strcmp(b, code) != 0) return false;
  memcpy(svcCode, b, sizeof svcCode);
  svcWrong = 0;
  svcWaiting = false;
  svcPrefs.putUChar("wrong", 0);
  return true;
}

/* USB serial, for the first-flash tool. "K?" asks; "K" and six digits stores the code on a unit that
   has none, and on a unit that has one checks it under the same three tries as the keypad. The
   replies are what altura_service_code.ps1 looks for: change them together. */
static void svcSerial(const char *arg, const char *unitName) {
  if (arg[0] == '?' && arg[1] == 0) {
    Serial.printf("[SVC] unit %s code %s\n", unitName, svcIsSet() ? "set" : "none");
    return;
  }
  if (!svcSixDigits(arg)) {
    Serial.println("[SVC] expected K? or K and six digits");
    return;
  }
  if (!svcIsSet()) {
    Serial.println(svcStore(arg) ? "[SVC] stored" : "[SVC] store failed");
    return;
  }
  switch (svcTry(arg)) {
    case SVC_OK: Serial.println("[SVC] match"); break;
    case SVC_LOCKED: Serial.printf("[SVC] waiting %lu s\n", (unsigned long)svcWaitLeftS()); break;
    default: Serial.println("[SVC] different"); break;
  }
}
