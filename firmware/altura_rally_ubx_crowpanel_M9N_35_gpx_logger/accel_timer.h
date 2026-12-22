/* accel_timer.h — Altura Rally Computer, GPX-logger variant: acceleration timer from GNSS speed.
   Plain C, no Arduino; tested on the PC by tests/test_accel.c. (v1.0.49-M9N-35 CHANGE 1)
   Standing start only: stand still (< ACC_STAND_KMH) for ACC_STAND_MS -> ARMED; the first sample at or
   above ACC_TRIGGER_KMH starts the run. The clock starts where the speed left 0, found by extending the
   least-squares line through the moving samples (>= ACC_STAND_KMH) of the first ACC_T0_FIT_MS back to
   0 km/h (one pair of samples 40 ms apart is too sensitive to Doppler noise), no earlier than one sample period before
   the last sample that was truly at rest (< ACC_REST_KMH). At 25 Hz the speed stays under the 2 km/h
   standing line for ~0.15 s after the car moves, so the standing line itself cannot be that bound. Speed crossings are interpolated linearly
   between samples; distance is integrated with the trapezoid rule and its crossings solved for speed
   changing linearly within the step. The run ends when every target is reached, when the speed falls
   ACC_LIFT_KMH below its maximum once that maximum has reached ACC_LIFT_MIN_KMH (v1.6.1-35-M9N BUG FIX 1), below ACC_STAND_KMH, after ACC_MAX_RUN_MS, or (aborted) when samples
   stop or the fix goes bad. Road grade: least-squares slope of altitude against distance over the run,
   anchored by the altitude averaged while standing. Time base: GNSS time of each epoch in ms (iTOW),
   not the arrival time, so serial and task jitter do not enter the result. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

#define ACC_STAND_KMH 2.0f
#define ACC_REST_KMH 0.5f     /* truly at rest: bounds how far back the start time may be extended */
#define ACC_T0_FIT_MS 400u    /* start time: line fitted through the moving samples of the first 400 ms */
#define ACC_T0_FIT_MAX_KMH 30.0f
#define ACC_STAND_MS 1000u
#define ACC_TRIGGER_KMH 3.0f
#define ACC_LIFT_KMH 5.0f
#define ACC_LIFT_MIN_KMH 24.14f /* v1.6.1-35-M9N BUG FIX 1 — 15 mph: a lift ends the run only after the car has been
                                   this fast. Below it a dip is part of rolling off the line, not the end of a run. */
#define ACC_MAX_GAP_MS 300u   /* or 2.5 sample periods at low rates */
#define ACC_MAX_RUN_MS 60000u
#define ACC_GRADE_MIN_M 50.0f
#define ACC_GRADE_MIN_N 10u
#define ACC_LOW_RATE_HZ 5.0f
#define ACC_MAX_TARGETS 6

#define ACC_KMH_PER_MPH 1.609344f
#define ACC_M_PER_MILE 1609.344f

typedef enum { ACC_IDLE = 0, ACC_ARMED, ACC_RUNNING, ACC_DONE } acc_phase_t;
typedef enum { ACC_TGT_SPEED = 0, ACC_TGT_DIST } acc_kind_t;

typedef struct {
  acc_kind_t kind;
  float from_kmh, to_kmh; /* ACC_TGT_SPEED: from 0 = standing start; to = the speed reached */
  float dist_m;           /* ACC_TGT_DIST */
  const char *label;      /* "0-60", "1/4 MI" ... */
} acc_target_t;

typedef struct {
  const acc_target_t *t;
  uint8_t n;
  bool mph; /* labels and display speeds in mph */
} acc_set_t;

extern const acc_set_t ACC_SET_MPH; /* 0-30, 0-60, 0-100, 60-100 mph, 1/8 mile, 1/4 mile */
extern const acc_set_t ACC_SET_KMH; /* 0-50, 0-100, 0-200, 100-200 km/h, 100 m, 1/4 mile */

typedef struct {
  float t_s[ACC_MAX_TARGETS];     /* seconds; < 0 = not reached */
  float v_kmh[ACC_MAX_TARGETS];   /* speed at a distance target (km/h); 0 otherwise */
  float v_max_kmh, dist_m, duration_s;
  bool aborted, low_rate, grade_valid;
  float grade_pct, climb_m;
} acc_result_t;

typedef struct {
  const acc_set_t *set;
  acc_phase_t phase;
  bool have_prev, standing, fit_done;
  uint32_t prev_ms, stand_since_ms, last_rest_ms, p1_ms; /* v1.5.5-35-M9N BUG FIX 1 — stand_last_ms
       removed: it existed only to serve the clamp base that truncated every launch. Do not add a
       tracker of the standing line back here; see clamp_base() in accel_timer.c. */
  float prev_kmh, p1_kmh;
  double t0_ms;
  uint16_t fit_n; double fit_t, fit_v, fit_tt, fit_tv; /* start-line fit, t relative to p1_ms */
  double cross_ms[ACC_MAX_TARGETS * 2]; /* GNSS ms each needed speed was crossed; < 0 = not yet */
  float cross_kmh[ACC_MAX_TARGETS * 2];
  uint8_t n_cross;
  float dist_m;
  float alt_m; bool alt_ok;            /* set by acc_set_alt() before each acc_step() */
  float alt_stand; bool alt_stand_ok, alt_missing;
  double alt_ref, fn, fd, fh, fdd, fdh;
  acc_result_t res;
} acc_state_t;

void acc_init(acc_state_t *s, const acc_set_t *set);
/* Switch the target set (unit change); drops a run in progress. */
void acc_set_targets(acc_state_t *s, const acc_set_t *set);
void acc_set_alt(acc_state_t *s, float alt_m, bool ok);
/* One epoch: GNSS time ms, speed km/h, fix good enough, measured rate Hz. True when a run just ended. */
bool acc_step(acc_state_t *s, uint32_t t_ms, float kmh, bool valid, float rate_hz);
void acc_restart(acc_state_t *s);
/* Seconds since the start while RUNNING (t_ms = current GNSS ms), else the last run's duration. */
float acc_elapsed(const acc_state_t *s, uint32_t t_ms);

/* runs CSV (one file per target set: runs_mph.csv / runs_kmh.csv). Speeds in the set's unit.
   Return the length written (snprintf semantics). */
int acc_csv_header(char *buf, size_t n, const acc_set_t *set);
/* v1.0.57-M9N-35 CHANGE 6 — id: the run's trace file /ALTURA/runs/<id>.csv ("" none); t0_ms: start time of the
   run in that trace's time base (ms after its first moving sample); rate_hz: measured sample rate. */
int acc_csv_line(char *buf, size_t n, const acc_set_t *set, const acc_result_t *r, const char *utc, const char *id, float t0_ms, float rate_hz);
/* A result counts for best times: not aborted and sampled at >= ACC_LOW_RATE_HZ. */
bool acc_result_counts(const acc_result_t *r);

#ifdef __cplusplus
}
#endif
