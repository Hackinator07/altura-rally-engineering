/* gpx_decide.h — Altura Rally Computer, GPX-logger variant: which fixes become track points.
   Plain C, no Arduino dependencies; tested on the PC by tests/test_gpx.c. (v1.0.48-M9N-35 CHANGE 1;
   v1.0.64-M9N-35 CHANGE 1 — rewritten: moving / stopped state, rally-shaped segments and files)
   A fix counts only with HDOP <= 4 and >= 4 satellites.
   STOPPED -> MOVING: speed >= GPX_MOVE_KMH and >= GPX_SACC_FACTOR x the receiver's own speed accuracy (sAcc),
     held for GPX_MOVE_MS, and >= GPX_MOVE_DIST_M from where the car stopped. Garage / forest drift fails this.
   MOVING -> STOPPED: speed < GPX_STOP_KMH for GPX_STOP_MS; one "stop" point is written there.
   While STOPPED no points at all (was: one every 10 s, which recorded position drift).
   While MOVING a point every GPX_MIN_DIST_M, at most one per GPX_MIN_DT_MS (5 a second).
   A position jump (implied speed > 2 x speed + 15 km/h) is dropped; GPX_JUMP_MAX in a row are taken as real
   and start a new segment (as cyd-gps).
   Segments and files, set from the LSPR 2024 itinerary (TC / start / stop-control waits 30 s - 10 min,
   refuel ~5 min, regroup 15-40 min, service 45-60 min):
     a stop of >= GPX_SEG_STOP_MS (a long halt, NOT a control wait: see the constant), a gap in
     fixes > GPX_SEG_GAP_MS or a TRIP reset -> new <trkseg>;
       a break from a fix gap or a jump run also sets GPX_F_GAP, written as <type>gap</type>.
     a stop of >= GPX_FILE_STOP_MS -> new file (one file per itinerary Section).
   When the car starts moving the caller is told (GPX_F_START) so it can write the launch: its last stationary
   fix and the fixes of the GPX_MOVE_MS confirmation window, before the current one. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#ifdef __cplusplus
extern "C" {
#endif

#define GPX_MIN_DIST_M 3.0             /* v1.0.98-M9N-35 CHANGE 1 — was 5.0; corner fidelity.
                                           Worst corner cutting on a 6 m radius drops 0.63 m -> 0.23 m.
                                           Costs ~21% more points, not ~67%: GPX_MIN_DT_MS below still
                                           caps the rate on straights, so the extra points land in
                                           corners, where they are wanted. */
#define GPX_MIN_DT_MS 200u               /* v1.0.64 — at most 5 points a second */
#define GPX_MOVE_KMH 5.0f
#define GPX_MOVE_MS 2000u
#define GPX_MOVE_DIST_M 10.0
#define GPX_STOP_KMH 2.0f
#define GPX_STOP_MS 3000u
#define GPX_SACC_FACTOR 3.0f
/* v1.5.4-35-M9N CHANGE 3 — 150000u, was 20000u. The 20 s came from the LSPR 2024 itinerary above, to
   catch the shortest control wait (30 s). Reversed deliberately on 2026-12-17 after measuring a real
   file, 20261216_220104.gpx: 7.18 mi and 38.6 min came out as 13 segments, and 8 of the 10 stop
   breaks were 24-119 s — traffic lights. A control wait is 30-60 s, which no duration threshold can
   tell apart from a light, so the stop rule cannot carry rally structure and was only fragmenting
   the track. The TRIP reset does carry it: the co-driver clears TRIP at the start line, that forces
   its own break, and it is the same deliberate act the field relies on (Gaia GPS has no stop
   detection at all; onX and the rally tripmaster apps pause on a button press). 150 s clears the
   longest light measured, 119 s, by half a minute and still breaks at the 175 s and 382 s halts.
   Every stop is in the file regardless, as <type>stop</type>. */
#define GPX_SEG_STOP_MS 150000u
#define GPX_FILE_STOP_MS (15u * 60u * 1000u)
#define GPX_HDOP_MAX 4.0f
#define GPX_SATS_MIN 4u
#define GPX_SEG_GAP_MS 5000u
#define GPX_JUMP_FACTOR 2.0
#define GPX_JUMP_PLUS_KMH 15.0
#define GPX_JUMP_MAX 3u

/* Result bits of gpx_decide() */
#define GPX_F_QOK 0x01u    /* the fix passed the quality test */
#define GPX_F_WRITE 0x02u  /* write the current fix */
#define GPX_F_NEWSEG 0x04u /* the first point written for this fix starts a new <trkseg> */
#define GPX_F_NEWFILE 0x08u /* ... and a new file (after a stop of >= GPX_FILE_STOP_MS) */
#define GPX_F_STOP 0x10u   /* the current fix is the point where the car stopped */
#define GPX_F_TRIP0 0x20u  /* the first point written is the first after a TRIP reset */
#define GPX_F_START 0x40u  /* the car just started moving: write the launch fixes, then the current one */
#define GPX_F_GAP 0x80u   /* v1.1.2-M9N-35 CHANGE 1 — the <trkseg> break before this point spans an
                            interval the receiver did not cover: a gap in fixes, or a run of rejected
                            jumps. The straight line back to the previous point is not a path the car
                            took. Last free bit of the uint8_t return. */

typedef struct {
  bool moving, have_last, anchored, cand, below, have_fix, seg_pending, trip_pending;
  bool gap_pending; /* v1.1.2-M9N-35 CHANGE 1 — the pending break is an unobserved-movement one */
  int32_t last_lat_e7, last_lon_e7;  /* last written point */
  uint32_t last_ms;
  float last_spd_kmh;
  int32_t anchor_lat_e7, anchor_lon_e7; /* where the car stopped */
  uint32_t stop_at_ms;   /* when the stop began */
  uint32_t cand_since;   /* first fix of the STOPPED -> MOVING confirmation window */
  uint32_t below_since;  /* first fix under GPX_STOP_KMH while MOVING */
  uint32_t last_fix_ms;
  uint8_t jumps;
  uint16_t pts_in_seg;   /* v1.5.4-35-M9N BUG FIX 5 — points written since the last NEWSEG */
  uint32_t n_accept, n_quality, n_still, n_dist, n_rate, n_jump, n_seg, n_file, n_start, n_stop;
} gpx_decide_t;

void gpx_decide_init(gpx_decide_t *d);
/* lat/lon in 1e-7 degrees, t_ms monotonic, speed km/h, sacc_kmh the receiver's speed accuracy (< 0 = unknown).
   Returns GPX_F_* bits. */
uint8_t gpx_decide(gpx_decide_t *d, int32_t lat_e7, int32_t lon_e7, uint32_t t_ms, float spd_kmh, float sacc_kmh, float hdop, uint8_t sats);
/* TRIP was reset: the next point written starts a new segment and carries the TRIP0 mark. */
void gpx_decide_mark_trip(gpx_decide_t *d);
/* Great-circle distance in metres between two 1e-7-degree positions (haversine). */
double gpx_dist_m(int32_t lat1_e7, int32_t lon1_e7, int32_t lat2_e7, int32_t lon2_e7);

#ifdef __cplusplus
}
#endif
