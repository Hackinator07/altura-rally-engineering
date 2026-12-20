#!/usr/bin/env python3
"""The kin-kon chime: trigger hysteresis and buzzer priority, run off the device.
                                                     (added v1.1.2-43-M9N CHANGE 1)

    python3 tests/test_kinkon.py          from the sketch folder; needs python3 and g++

Lifts kinkonRinging() and audibleTick() out of the sketch AS THEY STAND, compiles them against
stubs and drives them with a fake clock and a fake link. Covers the 100.0 / 99.0 hysteresis, the
mph-vs-km/h unit conversion that keeps the threshold physical, the master mute, a stale link, and
the ordering that guarantees a speed alarm always outranks the chime.
Exit status is the number of failed checks.
"""
import glob, os, re, subprocess, sys, tempfile

here = os.path.dirname(os.path.abspath(__file__))
inos = glob.glob(os.path.join(here, '..', '*.ino'))
assert len(inos) == 1, inos
L = open(inos[0], encoding='utf-8').read().split('\n')

def block(start_sub):
    a = [i for i, l in enumerate(L) if start_sub in l]
    assert len(a) == 1, (start_sub, len(a))
    a = a[0]
    d = 0
    for k in range(a, len(L)):
        d += L[k].count('{') - L[k].count('}')
        if d == 0 and k > a:
            return '\n'.join(L[a:k + 1])
    raise AssertionError(start_sub)

lifted = (block('static bool kinkonRinging(void) {') + '\n\n'
          + block('static void audibleTick(void) {') + '\n\n'
          + block('static void kkPreview_cb(lv_event_t *e) {'))

m = re.search(r'#define\s+KK_PREVIEW_MS\s+(\d+)u', '\n'.join(L))
assert m, 'KK_PREVIEW_MS not found in the sketch'
KK_PREVIEW_MS = int(m.group(1))

HARNESS = r"""
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <cmath>

/* ---- stubs standing in for the sketch and the buzzer module ---- */
#define BUZ_OFF 0u
#define BUZ_OVER_LIMIT 1u
#define BUZ_ALARM 2u
#define BUZ_ESCALATED 3u
#define BUZ_KINKON 4u
#define BAND_HYST_MPH 1
#define MODE_LIMIT 0
#define MODE_SPEEDO 1
#define MODE_RECCE 2

static uint32_t g_ms = 0;
static uint32_t millis(void) { return g_ms; }

struct Settings { bool audible; uint8_t limit; uint8_t mode; bool kinkon; };
static Settings cfg = { true, 0, MODE_LIMIT, false };

static bool  linkFix     = true;
static float linkMph     = 0.0f;
static bool  linkUnitK   = false;
static bool  g_linkOk    = true;
static bool  linkOkNow(void) { return g_linkOk; }

typedef struct { int unused; } lv_event_t;   /* the tap handler only does (void)e */
#define KK_PREVIEW_MS __KKMS__u
static uint32_t kkPreviewUntil = 0;

static int      buzSpdNow     = -1;
static uint8_t  buzLevelState = 0;
static uint8_t  buzAsked      = 0;
static uint8_t  g_playing     = 0;   /* what the buzzer is actually sounding */
static int      g_warnAbovePct = 10;
static unsigned upperWarn(void) { return (unsigned)(cfg.limit + (cfg.limit * g_warnAbovePct) / 100); }
static void buzzerSetLevel(uint8_t l) { g_playing = l; }
static void buzzerStop(void) { g_playing = 0; }

__LIFTED__

/* ---- checks ---- */
static int checks = 0, fails = 0;
static void CHECK(bool ok, const char *what) {
  checks++;
  if (ok) printf("PASS  %s\n", what);
  else { fails++; printf("FAIL  %s\n", what); }
}
static void reset(void) {
  g_ms = 1000; cfg.audible = true; cfg.limit = 0; cfg.mode = MODE_LIMIT; cfg.kinkon = true;
  linkFix = true; linkUnitK = false; linkMph = 0.0f; g_linkOk = true;
  buzSpdNow = 0; buzLevelState = 0; buzAsked = 0; g_playing = 0; kkPreviewUntil = 0;
  /* Silent is the buzzer's real initial state, and audibleTick() deliberately does NOT write the
     LEDC register when nothing was ever asked for (the v1.0.32 guarded stop), so a non-zero
     sentinel here would never be cleared and every "should be silent" check would fail. */
  audibleTick(); audibleTick();
}
static void feed_kmh(float kmh) {            /* link sends km/h */
  linkUnitK = true; linkMph = kmh; buzSpdNow = (int)(kmh + 0.5f);
  g_ms += 100; audibleTick();
}
static void tap(void) {                      /* a tap on the drawing, then one tick to resolve it */
  kkPreview_cb(nullptr);
  g_ms += 5; audibleTick();
}
static void idle(uint32_t ms) {              /* let time pass with nothing else asking for the buzzer */
  g_ms += ms; audibleTick();
}
static void feed_mph(float mph) {            /* link sends mph */
  linkUnitK = false; linkMph = mph; buzSpdNow = (int)(mph + 0.5f);
  g_ms += 100; audibleTick();
}

int main(void) {
  /* --- hysteresis, in km/h --- */
  reset();
  feed_kmh(99.9f);  CHECK(g_playing == 0,          "99.9 km/h: silent");
  feed_kmh(100.0f); CHECK(g_playing == BUZ_KINKON, "100.0 km/h exactly: starts");
  feed_kmh(140.0f); CHECK(g_playing == BUZ_KINKON, "140 km/h: still ringing, no upper bound");
  feed_kmh(99.5f);  CHECK(g_playing == BUZ_KINKON, "99.5 km/h: holds inside the 1 km/h gap");
  feed_kmh(98.9f);  CHECK(g_playing == 0,          "98.9 km/h: stops below 99.0");
  feed_kmh(99.5f);  CHECK(g_playing == 0,          "99.5 km/h on the way up: still silent");
  feed_kmh(100.1f); CHECK(g_playing == BUZ_KINKON, "re-arms with no separate arming step");

  /* --- the threshold is physical, not the displayed number --- */
  reset();
  feed_mph(62.0f);  CHECK(g_playing == 0,          "62.0 mph = 99.8 km/h: silent");
  feed_mph(62.2f);  CHECK(g_playing == BUZ_KINKON, "62.2 mph = 100.1 km/h: starts");
  reset();
  feed_mph(99.0f);  CHECK(g_playing == BUZ_KINKON, "99 mph: rings (not a 100-mph threshold)");

  /* --- gates --- */
  reset(); cfg.kinkon = false;
  feed_kmh(120.0f); CHECK(g_playing == 0,          "chime disabled: silent at 120 km/h");
  reset(); cfg.audible = false;
  feed_kmh(120.0f); CHECK(g_playing == 0,          "AUDIBLE ALARM off mutes the chime too");
  reset();
  feed_kmh(120.0f); CHECK(g_playing == BUZ_KINKON, "baseline: ringing");
  g_linkOk = false; g_ms += 100; audibleTick();
  CHECK(g_playing == 0,                            "stale link silences it");
  reset();
  feed_kmh(120.0f); linkFix = false; g_ms += 100; audibleTick();
  CHECK(g_playing == 0,                            "no fix silences it");

  /* --- a speed alarm always outranks the chime --- */
  reset(); cfg.limit = 30; g_warnAbovePct = 10;   /* alarm at 33 mph */
  linkUnitK = true; linkMph = 120.0f; buzSpdNow = 20; g_ms += 100; audibleTick();
  CHECK(g_playing == BUZ_KINKON,                   "over 100 km/h, under the limit: chime");
  buzSpdNow = 31; g_ms += 100; audibleTick();
  CHECK(g_playing == BUZ_OVER_LIMIT,               "over the limit: OVER_LIMIT takes the buzzer");
  buzSpdNow = 34; g_ms += 100; audibleTick();
  CHECK(g_playing == BUZ_ALARM,                    "over the warn band: ALARM outranks");
  buzSpdNow = 40; g_ms += 100; audibleTick();
  CHECK(g_playing == BUZ_ESCALATED,                "far over: ESCALATED outranks");
  buzSpdNow = 20; g_ms += 100; audibleTick();
  CHECK(g_playing == BUZ_KINKON,                   "back under the limit: chime resumes");

  /* --- the tier latch is not disturbed by the chime --- */
  reset(); cfg.limit = 30;
  linkUnitK = true; linkMph = 120.0f; buzSpdNow = 20; g_ms += 100; audibleTick();
  CHECK(buzLevelState == 0,                        "chime does not write the tier latch");

  /* --- Speedo mode has no limit tiers, but the chime still works --- */
  reset(); cfg.mode = MODE_SPEEDO; cfg.limit = 30;
  feed_kmh(120.0f); CHECK(g_playing == BUZ_KINKON, "Speedo mode: no tiers, chime still rings");

  /* --- v1.1.4-43-M9N CHANGE 2: tapping the drawing previews one strike --- */
  reset(); cfg.kinkon = false;              /* preview must not need the chime switched on */
  tap();   CHECK(g_playing == BUZ_KINKON, "tap with KINKON off: still previews");
  reset();
  tap();   CHECK(g_playing == BUZ_KINKON, "tap: one strike starts");
  idle(KK_PREVIEW_MS - 100); CHECK(g_playing == BUZ_KINKON, "still sounding before the deadline");
  idle(200);                 CHECK(g_playing == 0,          "stops itself after KK_PREVIEW_MS");

  reset();                                  /* no link at all: a bench unit must still preview */
  buzSpdNow = -1; g_linkOk = false;
  tap();   CHECK(g_playing == BUZ_KINKON, "no link: preview still sounds");

  reset(); cfg.audible = false;
  tap();   CHECK(kkPreviewUntil == 0,     "AUDIBLE off: the tap is refused outright");
  idle(50); CHECK(g_playing == 0,          "AUDIBLE off: silent");

  reset();
  tap(); uint32_t first = kkPreviewUntil;
  idle(100); tap();
  CHECK(kkPreviewUntil == first,          "tap while sounding: ignored, deadline not extended");

  reset();                                  /* a real alarm outranks the preview and ends it */
  cfg.limit = 30; cfg.mode = MODE_LIMIT;
  tap();   CHECK(g_playing == BUZ_KINKON, "preview sounding");
  feed_mph(40.0f);
  CHECK(g_playing != BUZ_KINKON && g_playing != 0, "a speed tier takes the buzzer from the preview");
  CHECK(kkPreviewUntil == 0,              "and the preview request is dropped, not resumed");

  reset();                                  /* AUDIBLE pulled mid-strike */
  tap(); idle(100); cfg.audible = false; idle(50);
  CHECK(g_playing == 0 && kkPreviewUntil == 0, "AUDIBLE off mid-strike: silenced and dropped");

  printf("\n%d checks, %d failures\n", checks, fails);
  return fails;
}
"""

src = HARNESS.replace('__LIFTED__', lifted).replace('__KKMS__', str(KK_PREVIEW_MS))
with tempfile.TemporaryDirectory() as td:
    cpp = os.path.join(td, 'kk.cpp'); exe = os.path.join(td, 'kk')
    open(cpp, 'w', encoding='utf-8').write(src)
    r = subprocess.run(['g++', '-std=c++17', '-O1', '-w', cpp, '-o', exe],
                       capture_output=True, text=True)
    if r.returncode:
        print(r.stderr[:4000]); sys.exit(1)
    out = subprocess.run([exe], capture_output=True, text=True)
    print(out.stdout)
    sys.exit(out.returncode)
