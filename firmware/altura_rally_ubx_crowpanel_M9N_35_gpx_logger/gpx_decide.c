/* gpx_decide.c — see gpx_decide.h (v1.0.48-M9N-35 CHANGE 1; v1.0.64-M9N-35 CHANGE 1 — moving / stopped state) */
/* Compiled only into the GPX-logger variant (-DALTURA_GPX_LOGGER) and the PC tests (-DGPX_HOST_TEST). */
#if defined(ALTURA_GPX_LOGGER) || defined(GPX_HOST_TEST)
#include "gpx_decide.h"
#include <math.h>
#include <string.h>

void gpx_decide_init(gpx_decide_t *d) { memset(d, 0, sizeof *d); }

void gpx_decide_mark_trip(gpx_decide_t *d) { d->trip_pending = true; d->seg_pending = true; }

double gpx_dist_m(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7) {
  const double k = 1e-7 * 3.14159265358979323846 / 180.0;
  double la1 = lat1_e7 * k, la2 = lat2_e7 * k;
  double dla = (lat2_e7 - lat1_e7) * k, dlo = (lon2_e7 - lon1_e7) * k;
  double a = sin(dla / 2) * sin(dla / 2) + cos(la1) * cos(la2) * sin(dlo / 2) * sin(dlo / 2);
  if (a > 1.0) a = 1.0;
  return 6371008.8 * 2.0 * atan2(sqrt(a), sqrt(1.0 - a));
}

static void take(gpx_decide_t *d, int32_t lat, int32_t lon, uint32_t t, float spd) {
  d->have_last = true;
  d->last_lat_e7 = lat;
  d->last_lon_e7 = lon;
  d->last_ms = t;
  d->last_spd_kmh = spd;
  d->n_accept++;
}

uint8_t gpx_decide(gpx_decide_t *d, int32_t lat, int32_t lon, uint32_t t, float spd, float sacc, float hdop, uint8_t sats) {
  if (!(hdop <= GPX_HDOP_MAX) || sats < GPX_SATS_MIN) { d->n_quality++; return 0; }
  uint8_t f = GPX_F_QOK;
  if (d->have_fix && t - d->last_fix_ms > GPX_SEG_GAP_MS) { d->seg_pending = true;
    d->gap_pending = true; } /* fixes stopped for a while; v1.1.2-M9N-35 CHANGE 1 — and the car may
       have moved while they were missing, so the break is marked */
  d->have_fix = true;
  d->last_fix_ms = t;

  if (!d->moving) {
    if (!d->anchored) { d->anchored = true; d->anchor_lat_e7 = lat; d->anchor_lon_e7 = lon; d->stop_at_ms = t; } /* power-on: stopped from now */
    bool mv = spd >= GPX_MOVE_KMH && (sacc < 0.0f || spd >= GPX_SACC_FACTOR * sacc);
    if (!mv) { d->cand = false; d->n_still++; return f; }
    if (!d->cand) { d->cand = true; d->cand_since = t; }
    if (t - d->cand_since < GPX_MOVE_MS || gpx_dist_m(d->anchor_lat_e7, d->anchor_lon_e7, lat, lon) < GPX_MOVE_DIST_M) { d->n_still++; return f; }
    /* MOVING */
    uint32_t stopped = d->cand_since - d->stop_at_ms;
    if (d->have_last && stopped >= GPX_FILE_STOP_MS) { f |= GPX_F_NEWFILE | GPX_F_NEWSEG; d->n_file++; }
    else if (!d->have_last || stopped >= GPX_SEG_STOP_MS || d->seg_pending) { f |= GPX_F_NEWSEG; if (d->have_last) d->n_seg++; }
    if (d->trip_pending) f |= GPX_F_TRIP0;
    if (d->gap_pending) f |= GPX_F_GAP; /* v1.1.2-M9N-35 CHANGE 1 */
    d->trip_pending = d->seg_pending = d->gap_pending = false;
    d->moving = true; d->cand = false; d->below = false; d->jumps = 0;
    d->n_start++;
    take(d, lat, lon, t, spd);
    return f | GPX_F_START | GPX_F_WRITE;
  }

  /* MOVING */
  if (spd < GPX_STOP_KMH) {
    if (!d->below) { d->below = true; d->below_since = t; }
    if (t - d->below_since >= GPX_STOP_MS) { /* STOPPED: one point here */
      d->moving = false; d->below = false; d->cand = false;
      d->anchored = true; d->anchor_lat_e7 = lat; d->anchor_lon_e7 = lon; d->stop_at_ms = d->below_since;
      if (d->seg_pending) { f |= GPX_F_NEWSEG; if (d->gap_pending) f |= GPX_F_GAP; /* v1.1.2-M9N-35 CHANGE 1 */
        d->n_seg++; d->seg_pending = d->gap_pending = false; }
      if (d->trip_pending) { f |= GPX_F_TRIP0; d->trip_pending = false; }
      d->n_stop++;
      take(d, lat, lon, t, spd);
      return f | GPX_F_WRITE | GPX_F_STOP;
    }
  } else {
    d->below = false;
  }
  double dist = gpx_dist_m(d->last_lat_e7, d->last_lon_e7, lat, lon);
  if (!d->seg_pending) {
    uint32_t dt = t - d->last_ms;
    if (dt < GPX_MIN_DT_MS) { d->n_rate++; return f; }
    if (dist < GPX_MIN_DIST_M) { d->n_dist++; return f; }
    double implied = dist / ((double)dt / 1000.0) * 3.6;
    double ref = spd > d->last_spd_kmh ? spd : d->last_spd_kmh;
    if (implied > GPX_JUMP_FACTOR * ref + GPX_JUMP_PLUS_KMH) {
      d->n_jump++;
      if (++d->jumps < GPX_JUMP_MAX) return f;
      d->seg_pending = d->gap_pending = true; /* v1.1.2-M9N-35 CHANGE 1 */ /* persistent: the old reference was the wrong one */
    }
  }
  d->jumps = 0;
  if (d->seg_pending) { f |= GPX_F_NEWSEG; if (d->gap_pending) f |= GPX_F_GAP; /* v1.1.2-M9N-35 CHANGE 1 */
    d->n_seg++; d->seg_pending = d->gap_pending = false; }
  if (d->trip_pending) { f |= GPX_F_TRIP0; d->trip_pending = false; }
  take(d, lat, lon, t, spd);
  return f | GPX_F_WRITE;
}
#endif /* ALTURA_GPX_LOGGER || GPX_HOST_TEST */
