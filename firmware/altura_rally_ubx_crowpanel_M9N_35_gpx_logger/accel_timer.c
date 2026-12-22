/* accel_timer.c — see accel_timer.h (v1.0.49-M9N-35 CHANGE 1; v1.5.5-35-M9N BUG FIX 1) */
/* Compiled only into the GPX-logger variant (-DALTURA_GPX_LOGGER) and the PC tests (-DGPX_HOST_TEST). */
#if defined(ALTURA_GPX_LOGGER) || defined(GPX_HOST_TEST)
#include "accel_timer.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#define M 1.609344f
static const acc_target_t TGT_MPH[6] = {
  { ACC_TGT_SPEED, 0.0f, 30.0f * M, 0, "0-30" },
  { ACC_TGT_SPEED, 0.0f, 60.0f * M, 0, "0-60" },
  { ACC_TGT_SPEED, 0.0f, 100.0f * M, 0, "0-100" },
  { ACC_TGT_SPEED, 60.0f * M, 100.0f * M, 0, "60-100" },
  { ACC_TGT_DIST, 0, 0, ACC_M_PER_MILE / 8.0f, "1/8 MI" },
  { ACC_TGT_DIST, 0, 0, ACC_M_PER_MILE / 4.0f, "1/4 MI" },
};
static const acc_target_t TGT_KMH[6] = {
  { ACC_TGT_SPEED, 0.0f, 50.0f, 0, "0-50" },
  { ACC_TGT_SPEED, 0.0f, 100.0f, 0, "0-100" },
  { ACC_TGT_SPEED, 0.0f, 200.0f, 0, "0-200" },
  { ACC_TGT_SPEED, 100.0f, 200.0f, 0, "100-200" },
  { ACC_TGT_DIST, 0, 0, 100.0f, "100 M" },
  { ACC_TGT_DIST, 0, 0, ACC_M_PER_MILE / 4.0f, "1/4 MI" },
};
#undef M
const acc_set_t ACC_SET_MPH = { TGT_MPH, 6, true };
const acc_set_t ACC_SET_KMH = { TGT_KMH, 6, false };

#define STAND_ALT_WEIGHT 5.0

static void res_clear(acc_result_t *r) {
  memset(r, 0, sizeof *r);
  for (int i = 0; i < ACC_MAX_TARGETS; i++) r->t_s[i] = -1.0f;
}

/* The distinct speeds the targets need crossing times for (from > 0 and to). */
static void build_cross(acc_state_t *s) {
  s->n_cross = 0;
  for (uint8_t i = 0; i < s->set->n; i++) {
    const acc_target_t *t = &s->set->t[i];
    if (t->kind != ACC_TGT_SPEED) continue;
    float need[2] = { t->from_kmh, t->to_kmh };
    for (int k = 0; k < 2; k++) {
      if (need[k] <= 0.0f) continue;
      bool have = false;
      for (uint8_t j = 0; j < s->n_cross; j++) if (fabsf(s->cross_kmh[j] - need[k]) < 0.01f) have = true;
      if (!have && s->n_cross < ACC_MAX_TARGETS * 2) s->cross_kmh[s->n_cross++] = need[k];
    }
  }
}

void acc_init(acc_state_t *s, const acc_set_t *set) {
  memset(s, 0, sizeof *s);
  s->set = set;
  build_cross(s);
  res_clear(&s->res);
}

void acc_set_targets(acc_state_t *s, const acc_set_t *set) { acc_init(s, set); }
void acc_restart(acc_state_t *s) { acc_init(s, s->set); }

void acc_set_alt(acc_state_t *s, float alt_m, bool ok) {
  s->alt_m = alt_m;
  s->alt_ok = ok && alt_m == alt_m; /* not NaN */
}

static void fit_add(acc_state_t *s, double d, double h, double w) {
  h -= s->alt_ref;
  s->fn += w; s->fd += w * d; s->fh += w * h; s->fdd += w * d * d; s->fdh += w * d * h;
}

/* v1.5.5-35-M9N BUG FIX 1 — the base of the lower clamp on the start time.
   The documented rule (see accel_timer.h) is the last sample TRULY AT REST, below ACC_REST_KMH,
   and the header says in as many words that the standing line cannot be this bound: at 25 Hz a
   launching car sits under ACC_STAND_KMH for about 0.15 s OF THE RUN ITSELF, so anything tracking
   the standing line lands inside the run and truncates its start.
   v1.1.33-M9N-35 BUG FIX 1 made it exactly that bound (the later of last_rest_ms and a new
   stand_last_ms, written on every standing epoch) to solve a real problem: last_rest_ms is never
   written for a car that creeps between ACC_REST_KMH and ACC_STAND_KMH through the whole arming
   window, and is zero until the first time the car rests after a power-on or a unit change, so
   alone it is sometimes no bound at all. The cure was worse: it cost every clean launch 0.08 s at
   4 m/s^2 and 0.32 s at 1.5 m/s^2, always flattering, on every 0-x, 1/8 and 1/4 the unit reports.
   So: use last_rest_ms when it belongs to the CURRENT standing window, which is the documented
   rule and the normal case; otherwise the car never came to rest in this window and the earliest
   time it is known to have been below the standing line is stand_since_ms, which is before the
   run rather than inside it. A run can only begin from ACC_ARMED and ACC_ARMED is only reached
   through the branch that sets stand_since_ms, so that fallback is always a real time.
   Signed difference, so a GNSS week rollover between the two still compares correctly. */
static uint32_t clamp_base(const acc_state_t *s) {
  if ((int32_t)(s->last_rest_ms - s->stand_since_ms) >= 0) return s->last_rest_ms;
  return s->stand_since_ms;
}

/* Where the speed left 0: line through (ta, va) and (tb, vb) back to 0, clamped to
   [last sample standing or at rest - one period, ta]. */
static double start_ms(const acc_state_t *s, uint32_t ta, float va, uint32_t tb, float vb) {
  double t0 = ta;
  if (vb > va && tb > ta) t0 = ta - va / ((vb - va) / (double)(tb - ta));
  double lo = (double)clamp_base(s) - (double)(tb - ta); /* v1.1.33-M9N-35 BUG FIX 1 — was last_rest_ms */
  if (t0 < lo) t0 = lo;
  if (t0 > ta) t0 = ta;
  return t0;
}

static void fit_t0_add(acc_state_t *s, uint32_t t, float v) {
  double x = (double)((int32_t)(t - s->p1_ms)), y = v;
  s->fit_n++; s->fit_t += x; s->fit_v += y; s->fit_tt += x * x; s->fit_tv += x * y;
}

/* Final start time from the fitted line; moves the distance covered so far with it. */
static void fit_t0_done(acc_state_t *s, uint32_t period_ms) {
  s->fit_done = true;
  double n = s->fit_n, den = n * s->fit_tt - s->fit_t * s->fit_t;
  if (s->fit_n < 2 || den <= 0.0) return;
  double slope = (n * s->fit_tv - s->fit_t * s->fit_v) / den; /* km/h per ms */
  if (slope <= 0.0) return;
  double icpt = (s->fit_v - slope * s->fit_t) / n;           /* km/h at p1_ms */
  double t0 = (double)s->p1_ms - icpt / slope;
  double lo = (double)clamp_base(s) - (double)period_ms; /* v1.1.33-M9N-35 BUG FIX 1 — was last_rest_ms */
  if (t0 < lo) t0 = lo;
  if (t0 > s->p1_ms) t0 = s->p1_ms;
  s->dist_m += s->p1_kmh / 2.0f / 3.6f * (float)((s->t0_ms - t0) / 1000.0); /* first segment starts at the new t0 */
  s->t0_ms = t0;
}

static void begin_run(acc_state_t *s, uint32_t t, float v) {
  res_clear(&s->res);
  for (uint8_t j = 0; j < s->n_cross; j++) s->cross_ms[j] = -1.0;
  s->t0_ms = start_ms(s, s->prev_ms, s->prev_kmh, t, v); /* provisional until the fit is done */
  s->p1_ms = t; s->p1_kmh = v;
  s->fit_done = false;
  s->fit_n = 0; s->fit_t = s->fit_v = s->fit_tt = s->fit_tv = 0.0;
  if (s->prev_kmh >= ACC_STAND_KMH) fit_t0_add(s, s->prev_ms, s->prev_kmh);
  fit_t0_add(s, t, v);
  s->dist_m = v / 2.0f / 3.6f * (float)((t - s->t0_ms) / 1000.0);
  s->res.v_max_kmh = v;
  s->phase = ACC_RUNNING;
  s->fn = s->fd = s->fh = s->fdd = s->fdh = 0.0;
  s->alt_missing = false;
  s->alt_ref = s->alt_stand_ok ? s->alt_stand : s->alt_m;
  if (s->alt_stand_ok) fit_add(s, 0.0, s->alt_stand, STAND_ALT_WEIGHT);
  /* the first sample may already be past a low target (e.g. 3 km/h is past nothing; harmless) */
  for (uint8_t j = 0; j < s->n_cross; j++)
    if (v >= s->cross_kmh[j]) s->cross_ms[j] = s->t0_ms + (double)s->cross_kmh[j] / v * (t - s->t0_ms);
}

static void grade(acc_state_t *s) {
  acc_result_t *r = &s->res;
  double den = s->fn * s->fdd - s->fd * s->fd;
  r->grade_valid = !s->alt_missing && s->fn >= ACC_GRADE_MIN_N && s->dist_m >= ACC_GRADE_MIN_M && den > 0.0;
  if (r->grade_valid) {
    double slope = (s->fn * s->fdh - s->fd * s->fh) / den;
    r->grade_pct = (float)(slope * 100.0);
    r->climb_m = (float)(slope * s->dist_m);
  }
}

static bool finish(acc_state_t *s, uint32_t last_ms, bool aborted) {
  if (!s->fit_done) fit_t0_done(s, 40u);
  grade(s);
  s->res.dist_m = s->dist_m;
  s->res.duration_s = (float)((last_ms - s->t0_ms) / 1000.0);
  s->res.aborted = aborted;
  s->phase = ACC_DONE;
  s->standing = false;
  return true;
}

/* Fraction of the step at which `need` more metres are covered, speed linear vp -> v over dt_s. */
static float dist_fraction(float vp, float v, float dt_s, float need) {
  float k = need * 3.6f / dt_s; /* need = dt*(vp f + (v-vp) f^2/2)/3.6 */
  float dv = v - vp;
  if (fabsf(dv) < 1e-4f) return vp > 0.0f ? k / vp : 1.0f;
  float disc = vp * vp + 2.0f * dv * k;
  if (disc < 0.0f) return 1.0f;
  float f = (-vp + sqrtf(disc)) / dv;
  return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
}

static double cross_of(const acc_state_t *s, float kmh) {
  if (kmh <= 0.0f) return s->t0_ms;
  for (uint8_t j = 0; j < s->n_cross; j++) if (fabsf(s->cross_kmh[j] - kmh) < 0.01f) return s->cross_ms[j];
  return -1.0;
}

static bool run_step(acc_state_t *s, uint32_t t, float v, float rate_hz) {
  if (!s->fit_done) {
    if ((t - s->p1_ms <= ACC_T0_FIT_MS && v <= ACC_T0_FIT_MAX_KMH) || s->fit_n < 2) fit_t0_add(s, t, v); /* at least 2 moving samples (1 Hz) */
    if (s->fit_n >= 2 && !(t - s->p1_ms < ACC_T0_FIT_MS && v < ACC_T0_FIT_MAX_KMH)) fit_t0_done(s, t - s->prev_ms);
  }
  float vp = s->prev_kmh;
  float dt_s = (float)(t - s->prev_ms) / 1000.0f;
  float before = s->dist_m;
  s->dist_m += (vp + v) / 2.0f / 3.6f * dt_s;
  if (rate_hz < ACC_LOW_RATE_HZ) s->res.low_rate = true;
  for (uint8_t j = 0; j < s->n_cross; j++) {
    float T = s->cross_kmh[j];
    if (s->cross_ms[j] < 0.0 && vp < T && v >= T) s->cross_ms[j] = s->prev_ms + (double)(T - vp) / (v - vp) * (t - s->prev_ms);
  }
  if (s->alt_ok) fit_add(s, s->dist_m, s->alt_m, 1.0); else s->alt_missing = true;
  bool all = true;
  for (uint8_t i = 0; i < s->set->n; i++) {
    const acc_target_t *g = &s->set->t[i];
    if (s->res.t_s[i] >= 0.0f) continue;
    if (g->kind == ACC_TGT_SPEED) {
      double a = cross_of(s, g->from_kmh), b = cross_of(s, g->to_kmh);
      if (a >= 0.0 && b >= 0.0) s->res.t_s[i] = (float)((b - a) / 1000.0);
    } else if (before < g->dist_m && s->dist_m >= g->dist_m) {
      float f = dist_fraction(vp, v, dt_s, g->dist_m - before);
      s->res.t_s[i] = (float)((s->prev_ms + (double)f * (t - s->prev_ms) - s->t0_ms) / 1000.0);
      s->res.v_kmh[i] = vp + (v - vp) * f;
    }
    if (s->res.t_s[i] < 0.0f) all = false;
  }
  if (v > s->res.v_max_kmh) s->res.v_max_kmh = v;
  /* v1.6.1-35-M9N BUG FIX 1 — the lift rule waits for ACC_LIFT_MIN_KMH; it was active from the first sample */
  bool lifted = s->res.v_max_kmh >= ACC_LIFT_MIN_KMH && v <= s->res.v_max_kmh - ACC_LIFT_KMH;
  if (all || v < ACC_STAND_KMH || lifted || (double)t - s->t0_ms > (double)ACC_MAX_RUN_MS)
    return finish(s, t, false);
  return false;
}

bool acc_step(acc_state_t *s, uint32_t t, float v, bool valid, float rate_hz) {
  bool done = false;
  uint32_t max_gap = ACC_MAX_GAP_MS;
  if (rate_hz > 0.0f && 2500.0f / rate_hz > (float)max_gap) max_gap = (uint32_t)(2500.0f / rate_hz);
  bool gap = s->have_prev && (t <= s->prev_ms || t - s->prev_ms > max_gap); /* t <= prev: week rollover or repeat */
  if (!valid || gap) {
    if (s->phase == ACC_RUNNING) done = finish(s, s->prev_ms, true);
    else if (s->phase == ACC_ARMED) s->phase = ACC_IDLE;
    s->standing = false;
    s->have_prev = valid;
    s->prev_ms = t; s->prev_kmh = v;
    return done;
  }
  if (s->phase == ACC_RUNNING) {
    done = run_step(s, t, v, rate_hz);
  } else if (v < ACC_STAND_KMH) {
    if (v < ACC_REST_KMH) s->last_rest_ms = t;
    if (!s->standing) { s->standing = true; s->stand_since_ms = t; s->alt_stand_ok = false; }
    if (s->alt_ok) {
      s->alt_stand = s->alt_stand_ok ? s->alt_stand + 0.05f * (s->alt_m - s->alt_stand) : s->alt_m; /* ~1 s at 25 Hz */
      s->alt_stand_ok = true;
    }
    if (t - s->stand_since_ms >= ACC_STAND_MS) s->phase = ACC_ARMED;
  } else {
    s->standing = false;
    if (s->phase == ACC_ARMED && v >= ACC_TRIGGER_KMH && s->have_prev) begin_run(s, t, v);
    else if (s->phase == ACC_ARMED && v >= ACC_TRIGGER_KMH) s->phase = ACC_IDLE;
    /* ARMED and creeping below the trigger: stays armed. DONE keeps showing the last run. */
  }
  s->have_prev = true;
  s->prev_ms = t; s->prev_kmh = v;
  return done;
}

bool acc_result_counts(const acc_result_t *r) { return !r->aborted && !r->low_rate; }

static int cat(char *buf, size_t n, size_t *len, const char *fmt, double v, const char *s1) {
  int k;
  if (*len >= n) return 0;
  if (s1) k = snprintf(buf + *len, n - *len, fmt, s1);
  else k = snprintf(buf + *len, n - *len, fmt, v);
  if (k > 0) *len += (size_t)k;
  return k;
}

int acc_csv_header(char *buf, size_t n, const acc_set_t *set) {
  size_t len = 0;
  const char *u = set->mph ? "mph" : "km/h";
  cat(buf, n, &len, "%s", 0, "utc");
  for (uint8_t i = 0; i < set->n; i++) {
    const acc_target_t *t = &set->t[i];
    char h[40];
    if (t->kind == ACC_TGT_SPEED) snprintf(h, sizeof h, ",%s %s s", t->label, u);
    else snprintf(h, sizeof h, ",%s s,%s %s", t->label, t->label, u);
    cat(buf, n, &len, "%s", 0, h);
  }
  char tail[80];
  snprintf(tail, sizeof tail, ",max %s,dist m,duration s,grade %%,climb m,flags,id,t0 ms,rate Hz\n", u); /* v1.0.57-M9N-35 CHANGE 6 — id, t0 ms, rate Hz added */
  cat(buf, n, &len, "%s", 0, tail);
  return (int)len;
}

int acc_csv_line(char *buf, size_t n, const acc_set_t *set, const acc_result_t *r, const char *utc, const char *id, float t0_ms, float rate_hz) {
  size_t len = 0;
  float k = set->mph ? 1.0f / ACC_KMH_PER_MPH : 1.0f;
  cat(buf, n, &len, "%s", 0, utc ? utc : "");
  for (uint8_t i = 0; i < set->n; i++) {
    if (r->t_s[i] >= 0.0f) cat(buf, n, &len, ",%.2f", r->t_s[i], NULL); else cat(buf, n, &len, "%s", 0, ",");
    if (set->t[i].kind == ACC_TGT_DIST) {
      if (r->t_s[i] >= 0.0f) cat(buf, n, &len, ",%.1f", r->v_kmh[i] * k, NULL); else cat(buf, n, &len, "%s", 0, ",");
    }
  }
  cat(buf, n, &len, ",%.1f", r->v_max_kmh * k, NULL);
  cat(buf, n, &len, ",%.1f", r->dist_m, NULL);
  cat(buf, n, &len, ",%.2f", r->duration_s, NULL);
  if (r->grade_valid) { cat(buf, n, &len, ",%.1f", r->grade_pct, NULL); cat(buf, n, &len, ",%.1f", r->climb_m, NULL); }
  else cat(buf, n, &len, "%s", 0, ",,");
  char fl[24];
  snprintf(fl, sizeof fl, ",%s%s", r->aborted ? "ABORTED " : "", r->low_rate ? "LOW-RATE" : ""); /* v1.0.57-M9N-35 CHANGE 6 — was the line end */
  cat(buf, n, &len, "%s", 0, fl);
  cat(buf, n, &len, ",%s", 0, id ? id : "");
  cat(buf, n, &len, ",%.0f", t0_ms, NULL);
  cat(buf, n, &len, ",%.1f", rate_hz, NULL);
  cat(buf, n, &len, "%s", 0, "\n");
  return (int)len;
}

float acc_elapsed(const acc_state_t *s, uint32_t t_ms) {
  if (s->phase == ACC_RUNNING) return (float)(((double)t_ms - s->t0_ms) / 1000.0);
  return s->res.duration_s;
}
#endif /* ALTURA_GPX_LOGGER || GPX_HOST_TEST */
