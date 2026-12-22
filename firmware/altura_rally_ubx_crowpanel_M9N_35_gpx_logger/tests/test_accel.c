/* tests/test_accel.c — PC tests for accel_timer.c (v1.0.49-M9N-35 CHANGE 1).
   gcc -std=c11 -DGPX_HOST_TEST -Wall -Wextra -O1 -fsanitize=address,undefined -I. tests/test_accel.c accel_timer.c -lm -o /tmp/test_accel && /tmp/test_accel */
#include "../accel_timer.h"
#include <stdio.h>
#include <math.h>
#include <string.h>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)
#define NEAR(a, b, tol) (fabs((double)(a) - (double)(b)) <= (tol))

/* Car standing at a known place, then constant acceleration a (m/s^2) from t_go (ms, between samples),
   sampled every period_ms; returns the result after the run ends. alt_slope = metres up per metre. */
static acc_result_t run_const(const acc_set_t *set, double a, double t_go, uint32_t period_ms, uint32_t t_start,
                              double vmax_kmh, double alt_slope, int *ended) {
  acc_state_t s; acc_init(&s, set);
  float rate = 1000.0f / (float)period_ms;
  *ended = 0;
  for (uint32_t t = t_start; t < t_start + 120000; t += period_ms) {
    double dt = (t - t_go) / 1000.0;
    double v = dt > 0 ? a * dt : 0.0;          /* m/s */
    double d = dt > 0 ? 0.5 * a * dt * dt : 0.0;
    double vk = v * 3.6;
    if (vk > vmax_kmh) vk = vmax_kmh - 10.0;   /* lift: ends the run */
    acc_set_alt(&s, (float)(250.0 + alt_slope * d), true);
    if (acc_step(&s, t, (float)vk, true, rate)) { *ended = 1; return s.res; }
  }
  return s.res;
}

static void test_mph_run(void) {
  int ended;
  double a = 4.0; /* m/s^2 */
  acc_result_t r = run_const(&ACC_SET_MPH, a, 105017.0, 40, 100000, 400.0, 0.0, &ended);
  CHECK(ended && !r.aborted && !r.low_rate);
  double v30 = 30 * 0.44704, v60 = 60 * 0.44704, v100 = 100 * 0.44704;
  CHECK(NEAR(r.t_s[0], v30 / a, 0.02));
  CHECK(NEAR(r.t_s[1], v60 / a, 0.02));
  CHECK(NEAR(r.t_s[2], v100 / a, 0.02));
  CHECK(NEAR(r.t_s[3], (v100 - v60) / a, 0.01));
  CHECK(NEAR(r.t_s[4], sqrt(2 * 201.168 / a), 0.02));
  CHECK(NEAR(r.t_s[5], sqrt(2 * 402.336 / a), 0.02));
  CHECK(NEAR(r.v_kmh[5], a * sqrt(2 * 402.336 / a) * 3.6, 0.3));
  printf("  mph run: 0-30 %.3f (%.3f) 0-60 %.3f (%.3f) 0-100 %.3f (%.3f) 60-100 %.3f (%.3f) 1/8 %.3f (%.3f) 1/4 %.3f (%.3f) @ %.1f\n",
         r.t_s[0], v30 / a, r.t_s[1], v60 / a, r.t_s[2], v100 / a, r.t_s[3], (v100 - v60) / a,
         r.t_s[4], sqrt(2 * 201.168 / a), r.t_s[5], sqrt(2 * 402.336 / a), r.v_kmh[5]);
}

static void test_kmh_run_low_rate(void) {
  int ended;
  double a = 3.0;
  acc_result_t r = run_const(&ACC_SET_KMH, a, 30450.0, 1000, 20000, 400.0, 0.0, &ended);
  CHECK(ended && r.low_rate);
  CHECK(NEAR(r.t_s[0], 50 / 3.6 / a, 0.3)); /* 1 Hz: tolerance as cyd-gps documents, +-0.1-0.5 s */
  CHECK(NEAR(r.t_s[1], 100 / 3.6 / a, 0.3));
  CHECK(NEAR(r.t_s[4], sqrt(2 * 100 / a), 0.4));
}

static void test_lift_ends_run(void) {
  int ended;
  acc_result_t r = run_const(&ACC_SET_MPH, 4.0, 5000.0, 40, 1000, 80.0, 0.0, &ended); /* lifts at 80 km/h (~50 mph) */
  CHECK(ended && !r.aborted);
  CHECK(r.t_s[0] > 0 && r.t_s[1] < 0 && r.t_s[2] < 0 && r.t_s[3] < 0); /* 0-30 yes, 0-60 not reached */
  CHECK(NEAR(r.v_max_kmh, 80.0, 0.6)); /* last sample under the 80 km/h cap: up to one 0.58 km/h step below */
}

static void test_grade(void) {
  int ended;
  acc_result_t r = run_const(&ACC_SET_MPH, 3.0, 5000.0, 40, 1000, 400.0, 0.05, &ended); /* 5 % uphill */
  CHECK(ended && r.grade_valid && NEAR(r.grade_pct, 5.0, 0.2));
  acc_result_t r2 = run_const(&ACC_SET_MPH, 3.0, 5000.0, 40, 1000, 400.0, -0.02, &ended);
  CHECK(r2.grade_valid && NEAR(r2.grade_pct, -2.0, 0.2));
}

static void test_gap_aborts(void) {
  acc_state_t s; acc_init(&s, &ACC_SET_MPH);
  uint32_t t = 0;
  for (; t <= 2000; t += 40) acc_step(&s, t, 0.3f, true, 25);
  CHECK(s.phase == ACC_ARMED);
  bool done = false;
  float v = 0;
  for (; t <= 4000; t += 40) { v += 0.5f; done |= acc_step(&s, t, v, true, 25); }
  CHECK(s.phase == ACC_RUNNING && !done);
  /* 400 ms with no epoch */
  done = acc_step(&s, t + 400, v + 5, true, 25);
  CHECK(done && s.res.aborted && s.phase == ACC_DONE);
}

static void test_bad_fix_aborts(void) {
  acc_state_t s; acc_init(&s, &ACC_SET_KMH);
  uint32_t t = 0;
  for (; t <= 1500; t += 40) acc_step(&s, t, 0.0f, true, 25);
  for (int i = 0; i < 20; i++, t += 40) acc_step(&s, t, 5.0f + i, true, 25);
  CHECK(s.phase == ACC_RUNNING);
  CHECK(acc_step(&s, t, 30.0f, false, 25) && s.res.aborted);
}

static void test_needs_stand(void) {
  acc_state_t s; acc_init(&s, &ACC_SET_MPH);
  uint32_t t = 0;
  for (; t < 900; t += 40) acc_step(&s, t, 0.5f, true, 25); /* 0.9 s standing: not armed */
  CHECK(s.phase == ACC_IDLE);
  acc_step(&s, t, 10.0f, true, 25);
  CHECK(s.phase == ACC_IDLE); /* moving off without arming does not start a run */
  /* creeping 1.5-2.9 km/h after arming keeps it armed */
  for (t += 40; t < 4000; t += 40) acc_step(&s, t, 0.2f, true, 25);
  CHECK(s.phase == ACC_ARMED);
  acc_step(&s, t, 2.5f, true, 25); t += 40;
  CHECK(s.phase == ACC_ARMED);
  acc_step(&s, t, 4.0f, true, 25);
  CHECK(s.phase == ACC_RUNNING);
}

static void test_week_rollover(void) {
  acc_state_t s; acc_init(&s, &ACC_SET_MPH);
  uint32_t t = 604798000u;
  for (int i = 0; i < 40; i++, t += 40) acc_step(&s, t, 0.1f, true, 25);
  CHECK(s.phase == ACC_ARMED);
  acc_step(&s, 20, 0.1f, true, 25); /* iTOW wrapped to the new week */
  CHECK(s.phase == ACC_IDLE);
}

static void test_restart_and_set_switch(void) {
  int ended;
  acc_state_t s; acc_init(&s, &ACC_SET_MPH);
  (void)ended;
  for (uint32_t t = 0; t <= 1200; t += 40) acc_step(&s, t, 0.0f, true, 25);
  CHECK(s.phase == ACC_ARMED);
  acc_set_targets(&s, &ACC_SET_KMH);
  CHECK(s.phase == ACC_IDLE && s.set == &ACC_SET_KMH && s.res.t_s[0] < 0);
  CHECK(s.n_cross == 3); /* 50, 100, 200 (100 shared with 100-200) */
  acc_init(&s, &ACC_SET_MPH);
  CHECK(s.n_cross == 3); /* 30, 60, 100 mph */
}

/* Doppler noise: +-0.3 km/h uniform on every sample (rest and moving), 20 seeds; mean error and
   worst error of 0-60 and 1/4 mile against the exact values. */
static uint32_t rng = 12345;
static double urand(void) { rng = rng * 1103515245u + 12345u; return ((rng >> 8) & 0xFFFF) / 65535.0; }
static void test_noise(void) {
  double a = 4.0, worst60 = 0, worstq = 0, sum60 = 0;
  for (int seed = 0; seed < 20; seed++) {
    rng = 1000 + seed;
    acc_state_t s; acc_init(&s, &ACC_SET_MPH);
    double t_go = 50000 + 13.0 * seed;
    int ended = 0;
    for (uint32_t t = 48000; t < 120000; t += 40) {
      double dt = (t - t_go) / 1000.0;
      double vk = (dt > 0 ? a * dt * 3.6 : 0.0) + (urand() - 0.5) * 0.6;
      if (vk < 0) vk = -vk;
      if (acc_step(&s, t, (float)vk, true, 25)) { ended = 1; break; }
    }
    CHECK(ended);
    double e60 = s.res.t_s[1] - 60 * 0.44704 / a, eq = s.res.t_s[5] - sqrt(2 * 402.336 / a);
    sum60 += e60;
    if (fabs(e60) > worst60) worst60 = fabs(e60);
    if (fabs(eq) > worstq) worstq = fabs(eq);
  }
  printf("  noise +-0.3 km/h, 20 runs: 0-60 mean err %+.3f s worst %.3f s; 1/4 mi worst %.3f s\n", sum60 / 20, worst60, worstq);
  CHECK(worst60 < 0.05 && worstq < 0.05);
}

static void test_csv(void) {
  char h[512], l[512];
  int n = acc_csv_header(h, sizeof h, &ACC_SET_MPH);
  CHECK(n > 0 && n < (int)sizeof h);
  CHECK(strcmp(h, "utc,0-30 mph s,0-60 mph s,0-100 mph s,60-100 mph s,1/8 MI s,1/8 MI mph,1/4 MI s,1/4 MI mph,max mph,dist m,duration s,grade %,climb m,flags,id,t0 ms,rate Hz\n") == 0);
  int ended;
  acc_result_t r = run_const(&ACC_SET_MPH, 4.0, 5000.0, 40, 1000, 400.0, 0.05, &ended);
  n = acc_csv_line(l, sizeof l, &ACC_SET_MPH, &r, "2026-11-28T04:40:00Z", "20261128_044000", -37.5f, 24.9f);
  CHECK(n > 0 && n < (int)sizeof l && l[n - 1] == '\n');
  int commas_h = 0, commas_l = 0;
  for (const char *p = h; *p; p++) commas_h += *p == ',';
  for (const char *p = l; *p; p++) commas_l += *p == ',';
  CHECK(commas_h == commas_l);
  CHECK(strstr(l, "2026-11-28T04:40:00Z,3.35,6.71,11.18,4.47,10.03,") == l);
  { size_t L = strlen(l), E = strlen(",,20261128_044000,-38,24.9\n"); CHECK(L > E && strcmp(l + L - E, ",,20261128_044000,-38,24.9\n") == 0); } /* flags empty, id, t0 ms, rate */
  acc_result_t r2 = run_const(&ACC_SET_MPH, 4.0, 5000.0, 40, 1000, 80.0, 0.0, &ended); /* lifts: 0-60 not reached */
  acc_csv_line(l, sizeof l, &ACC_SET_MPH, &r2, "x", "", 0.0f, 25.0f);
  commas_l = 0; for (const char *p = l; *p; p++) commas_l += *p == ',';
  CHECK(commas_h == commas_l && strstr(l, "x,3.35,,,,,,,,"));
  CHECK(acc_result_counts(&r) && acc_result_counts(&r2));
  r2.aborted = true; CHECK(!acc_result_counts(&r2));
  n = acc_csv_header(h, sizeof h, &ACC_SET_KMH);
  CHECK(strstr(h, "utc,0-50 km/h s,0-100 km/h s,0-200 km/h s,100-200 km/h s,100 M s,100 M km/h,1/4 MI s,1/4 MI km/h,max km/h") == h);
  printf("  csv: %s", l);
}

/* v1.5.5-35-M9N BUG FIX 1 — the start clamp, both ways it can go wrong.
   A car that creeps between ACC_REST_KMH and ACC_STAND_KMH through the whole arming window never
   writes last_rest_ms, so that alone is no bound (it is still 0 from acc_init). The run start must
   still be bounded by the standing window. The trace below trips the trigger and then ramps very
   slowly through the fit window, so the fitted line wants to run far back:
     bound from stand_since_ms (correct)      t0 is 2040 ms before the trigger
     no bound at all (last_rest_ms alone)     t0 is 6000 ms before the trigger
     bound from the standing line (v1.1.33)   t0 is   80 ms before the trigger
   The last of those also truncates every clean launch, which is what test_mph_run() catches.
   Together the two tests pin the clamp from both sides. */
static void test_creep_arm_bounded(void) {
  acc_state_t s; acc_init(&s, &ACC_SET_MPH);
  uint32_t t = 100000; const uint32_t P = 40;
  for (int i = 0; i < 10; i++) { acc_set_alt(&s, 250.0f, true); acc_step(&s, t, 8.0f, true, 25.0f); t += P; }
  uint32_t creep0 = t;
  for (int i = 0; i < 50; i++) { acc_set_alt(&s, 250.0f, true); acc_step(&s, t, 1.5f, true, 25.0f); t += P; }
  uint32_t trig = t;
  float v = 3.0f;
  for (int i = 0; i < 12; i++) { acc_set_alt(&s, 250.0f, true); acc_step(&s, t, v, true, 25.0f); t += P; v += 0.02f; }
  for (int i = 0; i < 40; i++) { acc_set_alt(&s, 250.0f, true); if (acc_step(&s, t, v, true, 25.0f)) break; t += P; v += 0.576f; }
  CHECK(s.fit_done);
  CHECK(s.last_rest_ms == 0); /* never below ACC_REST_KMH: that bound really is unusable here */
  double back = (double)trig - s.t0_ms;
  CHECK(back > 0.0);                                              /* the run started before the trigger */
  CHECK(back <= (double)(trig - creep0) + (double)P + 1.0);       /* but no earlier than the standing window */
}

/* v1.6.1-35-M9N BUG FIX 1 — the 2026-12-22 pull: off the line to 14 km/h, back to 7.7, then on to 113 km/h.
   The dip must not end the run. Then the other side of the rule: a peak just under ACC_LIFT_MIN_KMH does not end
   on a lift, one just over it does, and a creep that stops again is over with no target reached. */
static bool feed_ramp(acc_state_t *s, uint32_t *t, float *v, float to, float step) {
  bool done = false;
  while (!done && fabsf(*v - to) > 0.001f) {
    float d = to - *v;
    *v = fabsf(d) <= step ? to : *v + (d > 0 ? step : -step);
    acc_set_alt(s, 250.0f, true);
    done = acc_step(s, *t, *v, true, 25.0f);
    *t += 40;
  }
  return done;
}
static void feed_stand(acc_state_t *s, uint32_t *t) {
  for (int i = 0; i < 50; i++) { acc_set_alt(s, 250.0f, true); acc_step(s, *t, 0.0f, true, 25.0f); *t += 40; }
  CHECK(s->phase == ACC_ARMED);
}
static void test_rolloff_dip(void) {
  acc_state_t s; uint32_t t = 100000; float v = 0.0f;
  acc_init(&s, &ACC_SET_MPH); feed_stand(&s, &t);
  uint32_t go = t;
  CHECK(!feed_ramp(&s, &t, &v, 14.0f, 0.4f));
  CHECK(!feed_ramp(&s, &t, &v, 7.7f, 0.4f));
  CHECK(s.phase == ACC_RUNNING);
  CHECK(!feed_ramp(&s, &t, &v, 113.0f, 0.3f));
  CHECK(feed_ramp(&s, &t, &v, 100.0f, 0.4f)); /* the real lift still ends it */
  CHECK(!s.res.aborted && s.res.t_s[0] > 0 && s.res.t_s[1] > s.res.t_s[0]);
  double n60 = 35 + 16 + ceil((60.0 * 1.609344 - 7.7) / 0.3); /* samples to 60 mph, clock from the roll-off */
  CHECK(NEAR(s.res.t_s[1], n60 * 0.04, 0.1) && s.t0_ms <= go);
  /* just under the threshold: a lift does not end it */
  v = 0.0f; acc_init(&s, &ACC_SET_MPH); feed_stand(&s, &t);
  CHECK(!feed_ramp(&s, &t, &v, ACC_LIFT_MIN_KMH - 0.1f, 0.4f) && !feed_ramp(&s, &t, &v, 10.0f, 0.4f));
  /* and coming to a stop ends it, with nothing reached */
  CHECK(feed_ramp(&s, &t, &v, 0.0f, 0.4f));
  for (int i = 0; i < ACC_SET_MPH.n; i++) CHECK(s.res.t_s[i] < 0.0f);
  /* it can be used again straight away */
  v = 0.0f; feed_stand(&s, &t);
  CHECK(!feed_ramp(&s, &t, &v, ACC_LIFT_MIN_KMH + 0.1f, 0.4f) && feed_ramp(&s, &t, &v, 10.0f, 0.4f));
  CHECK(v > 18.0f);
}

int main(void) {
  test_csv();
  test_noise();
  test_mph_run(); test_kmh_run_low_rate(); test_lift_ends_run(); test_grade(); test_gap_aborts();
  test_bad_fix_aborts(); test_needs_stand(); test_week_rollover(); test_restart_and_set_switch();
  test_creep_arm_bounded(); /* v1.5.5-35-M9N BUG FIX 1 */
  test_rolloff_dip(); /* v1.6.1-35-M9N BUG FIX 1 */
  printf("%d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
