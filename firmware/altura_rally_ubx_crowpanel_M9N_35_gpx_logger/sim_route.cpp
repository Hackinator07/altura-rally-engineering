/* sim_route.cpp — see sim_route.h. (v1.0.69-M9N-35 CHANGE 1) */
#if defined(ALTURA_SIM) && defined(ALTURA_GPX_LOGGER)
#include <Arduino.h>
#include <math.h>
#include "gpx_logger.h"
#include "sim_route.h"

/* Virtual seconds per real second. The decider works entirely from the t_ms handed to
   gpxLoggerFix(), so a long service break costs a fraction of that on the bench.
   v1.0.69-M9N-35 CHANGE 4 — 2, was 10. The writer flushes on a 250 ms tick into a buffer that
   holds 4 points, so the write path absorbs about 16 points a second; at 10x the sim fed it 50 and
   46 % of the points were dropped (measured on the unit, 1469 of 3181). At 2x it feeds 10 a
   second, under two thirds of capacity, and the files come out whole. The run takes about 24 min. */
#define SIM_SPEEDUP 2
#define SIM_HZ 5                       /* fixes per virtual second, as the M9N is configured */
#define SIM_STEP_MS (1000 / SIM_HZ)    /* virtual ms between fixes */
#define SIM_REAL_MS (SIM_STEP_MS / SIM_SPEEDUP)
/* v1.5.5-35-M9N CHANGE 1 — the sketch's MIN SPEED gate at its default (GPS_MIN_SPEED_MPH 1.864 mph
   = 3.0 km/h). The route task feeds the logger in this build, so it makes the gate call the sketch
   makes in the production build. A parked leg's noise stays at or under 3.0, so it never passes. */
#define SIM_GATE_KMH 3.0f

/* A leg: how long, how fast, which way. Stopped legs get the drift and the poor speed accuracy a
   parked receiver really reports, so the multipath rejection is exercised rather than assumed. */
typedef struct { uint32_t secs; float kmh; float hdg; bool trip0; const char *name;
                 bool sw; /* v1.5.5-35-M9N CHANGE 1 — StageTrigger scripted over this leg: started on its
                             first fix, paused on its last. Last in the struct: the legs that do not
                             name it leave it false. */
} sim_leg_t;

static const sim_leg_t SIM_LEGS[] = {
  { 120,  0.0f,   0.0f, false, "parked (drift)" },      /* must write nothing at all */
  { 600, 60.0f,  45.0f, false, "transit" },
  {  60,  0.0f,  45.0f, false, "TC stop" },             /* > 20 s: segment break */
  {  20,  0.0f,  45.0f, false, "waiting" },
  { 480, 90.0f,  80.0f, true,  "STAGE 1", true },       /* TRIP reset at the start line; v1.5.5-35-M9N CHANGE 1 — with the stopwatch */
  {  30,  0.0f,  80.0f, false, "stage end" },
  {1200,  0.0f,  80.0f, false, "service" },             /* > 15 min: new file */
  { 300, 50.0f, 200.0f, false, "transit" },
  {  60,  0.0f, 200.0f, false, "finish" },
  /* v1.5.5-35-M9N CHANGE 1 — a second stage, to put the cases STAGE 1 does not reach through the
     real write path: TRIP reset, then a pull-forward to the line (13 m, enough for the decider to
     call it a start), a wait on the line, and a stage run WITHOUT the stopwatch, so the page has
     to pick the right launch of two and estimate the finish. Adds about 3 minutes to the run. */
  {  20,  0.0f, 200.0f, false, "start control" },
  {   4, 12.0f, 200.0f, true,  "pull forward" },        /* TRIP reset, then the creep to the line */
  {  25,  0.0f, 200.0f, false, "on the line" },
  { 300, 80.0f, 200.0f, false, "STAGE 2" },
  {  40,  0.0f, 200.0f, false, "stage 2 end" },
};
#define SIM_N (sizeof SIM_LEGS / sizeof SIM_LEGS[0])

static volatile bool simRunning = false;
static volatile uint8_t simLegIdx = 0;
/* v1.0.69-M9N-35 CHANGE 4 — the route runs once per power-on. RTC memory survives a watchdog or
   software reset but not a power cycle, so a crash part way through does not start the drive again
   on the next boot (which it did: it rewrote the first file and collided into ..._1.gpx). */
#define SIM_RAN_MAGIC 0x53494D52u /* "SIMR" */
static RTC_NOINIT_ATTR uint32_t simRan;

static uint32_t simRand(void) { static uint32_t s = 0x1234567u; s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
static float simNoise(float m) { return ((float)(simRand() % 2001) / 1000.0f - 1.0f) * m; }

static void simTask(void *) {
  /* Somewhere in the Keweenaw, where LSPR runs. Invented, not a real stage. */
  double lat = 47.1211000, lon = -88.5693000;
  uint32_t t = 10000;                 /* virtual ms */
  uint32_t utc = 8u * 3600u + 30u * 60u; /* 08:30:00 UTC of a made-up day */
  double tripKm = 41.7, totalKm = 163.4; /* v1.5.5-35-M9N CHANGE 1 — a car part way through its day. Not 0.0: the page
                                            takes a ride whose TRIP starts from zero for one that began at a TRIP reset,
                                            which is right on a car and made the opening transit here read as a stage. */
  for (uint8_t i = 0; i < SIM_N; i++) {
    simLegIdx = i;
    const sim_leg_t *L = &SIM_LEGS[i];
    Serial.printf("[SIM] leg %u/%u: %s, %lu s at %.0f km/h\n", (unsigned)(i + 1), (unsigned)SIM_N,
                  L->name, (unsigned long)L->secs, (double)L->kmh);
    if (L->trip0) {
      gpxLoggerTripMark();
      gpxLoggerNewFile(); /* v1.5.5-35-M9N CHANGE 1 — as clearInt_cb() has done since v1.3.1: a TRIP reset starts a
                             new file. The simulator was still only marking the point, so its files were not the
                             shape the unit writes. */
      tripKm = 0.0;
    }
    uint32_t n = L->secs * SIM_HZ;
    for (uint32_t k = 0; k < n; k++) {
      bool moving = L->kmh > 0.5f;
      float kmh = moving ? L->kmh + simNoise(2.0f) : fabsf(simNoise(3.0f)); /* parked: 0-3 km/h of nothing */
      float sacc = moving ? 0.3f : 1.5f;      /* parked: speed accuracy as poor as the "speed" */
      if (moving) {                            /* integrate along the heading */
        double m = (double)kmh / 3.6 * (SIM_STEP_MS / 1000.0);
        tripKm += m / 1000.0; totalKm += m / 1000.0; /* v1.5.5-35-M9N CHANGE 1 — the odometers the points carry (were a constant 0.0) */
        double rad = L->hdg * M_PI / 180.0;
        lat += m * cos(rad) / 111320.0;
        lon += m * sin(rad) / (111320.0 * cos(lat * M_PI / 180.0));
      } else {
        lat += simNoise(2.5f) / 111320.0;      /* a parked receiver wanders a couple of metres */
        lon += simNoise(2.5f) / (111320.0 * cos(lat * M_PI / 180.0));
      }
      uint32_t s = utc % 60u, mi = (utc / 60u) % 60u, h = (utc / 3600u) % 24u;
      /* v1.5.5-35-M9N CHANGE 1 — the stage-mark calls, before the fix they belong to, as in the sketch */
      gpxLoggerGate(kmh > SIM_GATE_KMH);
      if (L->sw && k == 0) gpxLoggerSwStart();
      if (L->sw && k == n - 1) gpxLoggerSwPause((n - 1) * SIM_STEP_MS);
      gpxLoggerFix((int32_t)llround(lat * 1e7), (int32_t)llround(lon * 1e7), 320.0f + simNoise(1.5f),
                   kmh, L->hdg, 1.0f /* v1.1.14-M9N-35 CHANGE 2 — hdgacc_deg */, 14, 0.8f,
                   3, 1.1f, 1.4f, /* v1.6.0-35-M9N GPX1.1-STD — fix_type, vdop, pdop */
                   sacc,
                   2026, 11, 29, (uint8_t)h, (uint8_t)mi, (uint8_t)s,
                   (int32_t)((t % 1000u) * 1000000u), /* nano within the second */
                   tripKm, totalKm, t); /* v1.5.5-35-M9N CHANGE 1 — were 0.0, 0.0 */
      t += SIM_STEP_MS;
      if ((t / 1000u) != ((t - SIM_STEP_MS) / 1000u)) utc++;
      vTaskDelay(pdMS_TO_TICKS(SIM_REAL_MS ? SIM_REAL_MS : 1));
    }
  }
  simRunning = false;
  gpxLinkMuteSet(false); /* v1.0.69-M9N-35 CHANGE 4 — the driver link speaks again */
  Serial.println("[SIM] route finished — download the GPX files and check the legs");
  vTaskDelete(NULL);
}

void simRouteBegin(void) {
  if (simRunning) return;
  if (simRan == SIM_RAN_MAGIC) { /* v1.0.69-M9N-35 CHANGE 4 — this power-on has had its drive */
    gpxLinkMuteSet(false);       /* a reset part way through left the link muted */
    Serial.println("[SIM] route already run this power cycle — power-cycle the unit to run it again");
    return;
  }
  simRan = SIM_RAN_MAGIC;
  simRunning = true;
  /* v1.0.69-M9N-35 CHANGE 4 — the 4.3" driver link writes four sentences per fix on the same UART
     as the console, which buried the [SIM] and [GPX] lines. Muted for the duration of the drive. */
  gpxLinkMuteSet(true);
  Serial.printf("[SIM] scripted drive, %u legs, %dx speed, driver link muted until it ends\n",
                (unsigned)SIM_N, SIM_SPEEDUP);
  xTaskCreatePinnedToCore(simTask, "SIM", 4096, NULL, 1, NULL, 0);
}
bool simRouteRunning(void) { return simRunning; }
const char *simRouteLeg(void) { return simRunning ? SIM_LEGS[simLegIdx].name : "idle"; }
#endif /* ALTURA_SIM && ALTURA_GPX_LOGGER */
