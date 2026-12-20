/* tests/stage_gpx.c — writes GPX rides of scripted stages for tests/test_stage.js. (v1.5.5-35-M9N CHANGE 1 / 2)
   Each ride goes through the REAL decider (gpx_decide.c), the REAL mark logic (gpx_marks.c) and the
   REAL formatter (gpx_format.c), so the page's stage finder is tested on the text the unit writes.
   What is NOT real is lg_fix() below: gpxLoggerFix() lives in gpx_logger.cpp, which needs the SD
   card and FreeRTOS and cannot be built on a PC, so its point assembly (launch ring, segment break,
   one mark per point, mark consumed only when written) is repeated here by hand. Keep the two in
   step. The pending buffer is not modelled; tests/test_gpx.c pins the sizes instead.

   Build & run from the sketch folder:
     gcc -std=c11 -DGPX_HOST_TEST -Wall -Wextra -O1 -fsanitize=address,undefined -I. tests/stage_gpx.c \
       gpx_decide.c gpx_format.c gpx_marks.c -lm -o /tmp/stage_gpx && mkdir -p /tmp/stage_out && \
       /tmp/stage_gpx /tmp/stage_out && node tests/test_stage.js /tmp/stage_out
   Writes <name>.gpx (the ride from the TRIP reset on), <name>_pre.gpx (what came before it) and
   truth.json (what each stage really was). */
#include "../gpx_decide.h"
#include "../gpx_format.h"
#include "../gpx_marks.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>

#define RING_N 2        /* GPX_LAUNCH_N in gpx_logger.cpp */
#define RING_MS 1000u   /* GPX_LAUNCH_MS */
#define STEP_MS 40u     /* the M9N at 25 Hz */
#define GATE_KMH 3.0f   /* GPS_MIN_SPEED_MPH 1.864 mph, the MIN SPEED default */
#define LAT0 471211000
#define LON0 -885693000

typedef struct {
  gpx_decide_t dec; gpx_marks_t mk;
  gpx_point_t ring[RING_N]; uint8_t rn, rh; uint32_t ringLast;
  bool first, marks; FILE *f;
  uint8_t drop_pct; uint32_t drops;
} lg_t;

static gpx_utc_t utc_of(uint32_t ms) { /* 2026-12-19T15:00:00.000Z + ms; every scenario is under an hour */
  gpx_utc_t t = { 2026, 12, 19, 15, (uint8_t)((ms / 60000u) % 60u), (uint8_t)((ms / 1000u) % 60u), (uint16_t)(ms % 1000u) };
  return t;
}
static void lg_open(lg_t *L, const char *dir, const char *name, uint32_t now) {
  char path[512], hdr[512];
  if (L->f) { fputs(GPX_TAIL, L->f); fclose(L->f); }
  snprintf(path, sizeof path, "%s/%s.gpx", dir, name);
  L->f = fopen(path, "w");
  if (!L->f) { perror(path); exit(2); }
  gpx_utc_t t = utc_of(now);
  gpx_fmt_header(hdr, sizeof hdr, name, "Altura host test", &t);
  fputs(hdr, L->f);
  L->first = true;
}
static uint32_t ds = 777u;
static unsigned drop_roll(void) { ds = ds * 1664525u + 1013904223u; return (ds >> 16) % 100u; }
/* gpxLoggerFix(), from the stage-mark requests down. gate: 0 not evaluated, 1 false, 2 true. */
static void lg_fix(lg_t *L, int32_t lat, int32_t lon, float kmh, uint32_t now, double trip_km, double total_km,
                   uint8_t gate, bool swStart, bool swPause, uint32_t pauseMs, bool newFile) {
  gpx_utc_t mkT = utc_of(now);
  if (L->marks) {
    if (gate) gpx_marks_gate(&L->mk, gate == 2, now, &mkT);
    if (swStart) gpx_marks_sw_start(&L->mk, &mkT);
    if (swPause) gpx_marks_sw_pause(&L->mk, pauseMs);
    if (newFile) gpx_marks_newfile(&L->mk);
  }
  uint8_t f = gpx_decide(&L->dec, lat, lon, now, kmh, 0.3f, 0.8f, 16);
  gpx_point_t p;
  memset(&p, 0, sizeof p);
  p.lat_e7 = lat; p.lon_e7 = lon; p.alt_m = 320.0f; p.spd_kmh = kmh; p.hdg_deg = 0.0f; p.hdgacc_deg = 1.0f; p.hdop = 0.8f; p.sats = 16;
  p.trip_km = trip_km; p.total_km = total_km;
  p.mk = GPX_MK_NONE;
  p.kind = (f & GPX_F_STOP) ? GPX_KIND_STOP : (f & GPX_F_TRIP0) ? GPX_KIND_TRIP0 : (f & GPX_F_GAP) ? GPX_KIND_GAP : GPX_KIND_NONE;
  p.t = mkT;
  if (!(f & GPX_F_WRITE)) {
    if ((f & GPX_F_QOK) && !L->dec.moving && now - L->ringLast >= RING_MS) {
      L->ringLast = now;
      L->ring[L->rh] = p;
      L->rh = (uint8_t)((L->rh + 1) % RING_N);
      if (L->rn < RING_N) L->rn++;
    }
    return;
  }
  uint8_t mk = L->marks ? gpx_marks_peek(&L->mk, &p, now) : GPX_MK_NONE;
  char line[GPX_POINT_MAX];
  int n = gpx_fmt_point(line, sizeof line, &p);
  if (n <= 0 || n >= (int)sizeof line) { fprintf(stderr, "point too long\n"); exit(2); }
  if (L->drop_pct && drop_roll() < L->drop_pct) { /* the pending buffer was full: the point is gone, with its <type>;
                                                     the mark stays pending and the ring is spent, as on the unit */
    L->drops++; L->rn = 0; L->rh = 0;
    return;
  }
  if ((f & GPX_F_NEWSEG) && !L->first) fputs(GPX_SEGBREAK, L->f);
  if (f & GPX_F_START) {
    uint8_t idx = (uint8_t)((L->rh + RING_N - L->rn) % RING_N);
    for (uint8_t i = 0; i < L->rn; i++) {
      char lb[GPX_POINT_MAX];
      gpx_fmt_point(lb, sizeof lb, &L->ring[idx]);
      idx = (uint8_t)((idx + 1) % RING_N);
      fputs(lb, L->f);
    }
  }
  fputs(line, L->f);
  L->first = false;
  if (mk != GPX_MK_NONE) gpx_marks_pop(&L->mk, mk);
  L->rn = 0; L->rh = 0;
}

/* ---- scenarios ---- */
typedef struct { char op; uint32_t ms; float v0, v1; } step_t;
#define R(ms, a, b) { 'r', ms, a, b } /* speed a -> b km/h over ms */
#define T { 'T', 0, 0, 0 }            /* TRIP reset: mark + new file, as clearInt_cb() */
#define A { 'A', 0, 0, 0 }            /* arm StageTrigger */
#define P { 'P', 0, 0, 0 }            /* tap the pill: pause */
#define S { 'S', 0, 0, 0 }            /* truth: the stage starts at the next rise of the gate */
#define F { 'F', 0, 0, 0 }            /* truth: the flying finish is here */
#define END { 0, 0, 0, 0 }
#define ARRIVE R(10000, 40, 40), R(3000, 40, 0), R(30000, 0, 0)
#define LAUNCH R(9000, 0, 110)
#define BODY R(60000, 110, 70), R(60000, 70, 120), R(80000, 120, 120)
#define CONTROL R(40000, 0, 0), R(8000, 0, 60), R(60000, 60, 60), R(5000, 60, 0), R(20000, 0, 0)

typedef struct {
  const char *name; bool marks; const char *expect;
  uint32_t lag_ms;  /* how long after a TRIP reset the file really changes. On the unit the writer task does it on its
                       next pass (250 ms tick plus a flush, 440 ms measured on the bench), so points written in between
                       still go to the OLD ride. With the car standing nothing is written and the lag does not show. */
  uint8_t drop_pct; /* points lost to a full pending buffer, per cent. The 2x simulator run on the bench lost 28 %. */
  step_t s[40];
} scen_t;

static const scen_t SC[] = {
  { "clean_sw", true, "exact,sw", 0, 0, { ARRIVE, T, A, R(20000, 0, 0), S, LAUNCH, BODY, P, F, R(4000, 120, 0), CONTROL, END } },
  { "clean_est", true, "exact,est", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* brakes hard, then rolls 170 m to the control: the finish is the braking, not the last metres */
  { "brake_roll", true, "exact,est", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, BODY, F, R(3000, 120, 25), R(25000, 25, 25), R(1500, 25, 0), CONTROL, END } },
  /* a slow corner, then flat out to the line: the corner is not the finish */
  { "corner_finish", true, "exact,est", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, BODY, R(3000, 120, 40), R(6000, 40, 85), F, R(3500, 85, 0), CONTROL, END } },
  /* TRIP reset, a 14 m creep to the line that the decider logs as a start, 25 s on the line */
  { "pull_forward", true, "exact,est", 0, 0, { ARRIVE, T, R(15000, 0, 0), R(2000, 0, 12), R(2500, 12, 12), R(1500, 12, 0), R(25000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* a spin: stopped 5 s mid-stage, which is not the finish control */
  { "spin", true, "exact,est", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, R(60000, 110, 70), R(2000, 70, 0), R(5000, 0, 0), R(6000, 0, 100), R(60000, 100, 120), R(80000, 120, 120), F, R(4000, 120, 0), CONTROL, END } },
  /* the ride ends at speed (power lost): there is no finish to find */
  { "no_finish", true, "exact,none", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, BODY, F, END } },
  /* the stopwatch was armed before the pull-forward and started on it; its pause is still the finish */
  { "sw_on_creep", true, "exact,swf", 0, 0, { ARRIVE, T, A, R(15000, 0, 0), R(2000, 0, 12), R(2500, 12, 12), R(1500, 12, 0), R(25000, 0, 0), S, LAUNCH, BODY, P, F, R(4000, 120, 0), CONTROL, END } },
  /* TRIP reset pressed on the move: no standing start in the ride at all */
  { "rolling_reset", true, "rolling,est", 0, 0, { R(20000, 60, 60), S, T, R(5000, 60, 110), BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* the same clean stage as logged by firmware without marks */
  { "old_file", false, "estimated,est", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* stalls 4 s, 60 m off the line: the stage still started at the first launch */
  { "stall", true, "exact,est", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, R(4000, 0, 50), R(1500, 50, 0), R(4000, 0, 0), R(9000, 0, 110), BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* TRIP reset pressed one second AFTER the car moved off: the launch mark must survive the new file */
  { "late_reset", true, "exact,est", 0, 0, { ARRIVE, R(20000, 0, 0), S, R(1000, 0, 12), T, R(8000, 12, 110), BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* TRIP reset pressed while rolling up to the line, then 30 s on the line: an ordinary start */
  { "rolling_then_wait", true, "exact,est", 0, 0, { R(20000, 30, 30), T, R(2000, 30, 0), R(30000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* the pull-forward again, as logged by firmware without marks: the wait on the line still moves the start */
  { "old_pull_forward", false, "estimated,est", 0, 0, { ARRIVE, T, R(15000, 0, 0), R(2000, 0, 12), R(2500, 12, 12), R(1500, 12, 0), R(25000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* TRIP reset on the move, with the writer's lag: the point carrying <type>trip0</type> is the LAST point of the
     ride being closed, and the new ride starts without it. Its TRIP figure still starts from zero. */
  { "rolling_lag", true, "rolling,est", 480, 0, { R(20000, 60, 60), S, T, R(5000, 60, 110), BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* TRIP reset pressed one second after the car stops, before the logger has called it a stop: the mark is spent
     on the stop point, whose <type> is "stop", so no point says trip0 at all */
  { "reset_on_stop", true, "exact,est", 300, 0, { R(10000, 40, 40), R(3000, 40, 0), R(1000, 0, 0), T, R(30000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* TRIP reset while creeping up to the line, then 25 s on it: no mark in the new ride, and an ordinary start */
  { "creep_lag", true, "exact,est", 480, 0, { R(20000, 8, 8), T, R(3000, 8, 8), R(1000, 8, 0), R(25000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  /* three points in ten lost to a full buffer, as on the 2x simulator run: marks must survive it */
  { "drops", true, "exact,est", 0, 30, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), CONTROL, END } },
  { "drops_sw", true, "exact,sw", 0, 30, { ARRIVE, T, A, R(20000, 0, 0), S, LAUNCH, BODY, P, F, R(4000, 120, 0), CONTROL, END } },
  /* the stopwatch was only armed at the stop control and timed the transit: it is not the stage */
  { "sw_late", true, "exact,est", 0, 0, { ARRIVE, T, R(20000, 0, 0), S, LAUNCH, BODY, F, R(4000, 120, 0), R(20000, 0, 0), A, R(20000, 0, 0), R(8000, 0, 60), R(30000, 60, 60), P, R(30000, 60, 60), R(5000, 60, 0), R(20000, 0, 0), END } },
};
#define NSC (sizeof SC / sizeof SC[0])

static uint32_t rs = 20261219u;
static float noise(float a) { rs = rs * 1664525u + 1013904223u; return ((float)((rs >> 8) & 0xFFFF) / 32767.5f - 1.0f) * a; }

static void run(const scen_t *sc, const char *dir, FILE *truth, bool last) {
  lg_t L; memset(&L, 0, sizeof L);
  gpx_decide_init(&L.dec); gpx_marks_init(&L.mk);
  L.marks = sc->marks; L.drop_pct = sc->drop_pct;
  bool switchPend = false; uint32_t switchAt = 0;
  char pre[64]; snprintf(pre, sizeof pre, "%s_pre", sc->name);
  uint32_t now = 0;
  lg_open(&L, dir, pre, now);
  double north_m = 0.0, trip_m = 12345.0, total_m = 67890.0; /* a car part way through its day: TRIP is not at zero until it is reset */
  double stage_m = 0.0; /* truth only: what the odometer would read had it never been reset */
  bool armed = false, seenStopped = false, swRun = false, wantStart = false, tripReq = false, newFile = false, swPauseReq = false;
  uint32_t swStartNow = 0, pauseMs = 0;
  long t0 = -1, t1 = -1, swms = -1; double d0 = 0.0, d1 = -1.0;
  for (const step_t *st = sc->s; st->op; st++) {
    switch (st->op) {
      case 'T': tripReq = true; newFile = true; trip_m = 0.0; switchPend = true; switchAt = now + sc->lag_ms; break;
      case 'A': armed = true; seenStopped = false; break;
      case 'P': if (swRun) { swRun = false; armed = false; pauseMs = now - swStartNow; swPauseReq = true; swms = (long)pauseMs; } break;
      case 'S': wantStart = true; break;
      case 'F': t1 = (long)now; d1 = stage_m; break;
      default: break;
    }
    if (st->op != 'r') continue;
    for (uint32_t e = 0; e < st->ms; e += STEP_MS) {
      now += STEP_MS;
      float v = st->v0 + (st->v1 - st->v0) * (float)(e + STEP_MS) / (float)st->ms;
      v = v > 0.5f ? v + noise(0.15f) : (float)fabs(noise(0.08f)); /* a real M9N's speed noise, moving and parked */
      north_m += (double)v / 3.6 * (STEP_MS / 1000.0);
      bool gate = v > GATE_KMH;
      if (gate) { double m = (double)v / 3.6 * (STEP_MS / 1000.0); trip_m += m; total_m += m; stage_m += m; }
      if (wantStart && gate) { wantStart = false; t0 = (long)now; d0 = stage_m - (double)v / 3.6 * (STEP_MS / 1000.0); }
      bool swStart = false;
      if (!gate) seenStopped = true;
      else if (armed && !swRun && seenStopped) { swRun = true; swStartNow = now; swStart = true; }
      if (switchPend && now > switchAt) { switchPend = false; lg_open(&L, dir, sc->name, now); } /* the writer gets to it */
      if (tripReq) { gpx_decide_mark_trip(&L.dec); tripReq = false; }
      lg_fix(&L, LAT0 + (int32_t)llround(north_m * 89.93) /* 1 m north = 89.93 e-7 deg on gpx_dist_m()'s sphere */, LON0, v, now, trip_m / 1000.0, total_m / 1000.0,
             gate ? 2 : 1, swStart, swPauseReq, pauseMs, newFile);
      swPauseReq = false; newFile = false;
    }
  }
  if (switchPend) lg_open(&L, dir, sc->name, now);
  if (L.f) { fputs(GPX_TAIL, L.f); fclose(L.f); }
  fprintf(truth, "  {\"name\":\"%s\",\"expect\":\"%s\",\"t0\":%ld,\"t1\":%ld,\"sw\":%ld,\"d\":%.1f}%s\n",
          sc->name, sc->expect, t0, t1, swms, d1 >= 0.0 ? d1 - d0 : -1.0, last ? "" : ",");
}

int main(int argc, char **argv) {
  if (argc < 2) { fprintf(stderr, "usage: stage_gpx <output folder>\n"); return 2; }
  char path[512]; snprintf(path, sizeof path, "%s/truth.json", argv[1]);
  FILE *truth = fopen(path, "w");
  if (!truth) { perror(path); return 2; }
  fputs("[\n", truth);
  for (size_t i = 0; i < NSC; i++) run(&SC[i], argv[1], truth, i + 1 == NSC);
  fputs("]\n", truth);
  fclose(truth);
  printf("%u scenarios written to %s\n", (unsigned)NSC, argv[1]);
  return 0;
}
