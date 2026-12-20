/* gpx_marks.h — Altura Rally Computer, GPX-logger variant: stage marks. (v1.5.5-35-M9N CHANGE 1)
   Plain C, no Arduino dependencies; tested on the PC by tests/test_gpx.c.

   Three instants the track alone cannot give, each written as ONE extra field on a point that is
   being written anyway — <altura:mk>go UTC</altura:mk>, <altura:mk>sw0 UTC</altura:mk>,
   <altura:mk>sw1 MS</altura:mk> — and never as a point of its own:
     go   the car passed the MIN SPEED gate after standing. This is the gate StageTrigger starts
          its clock on and the odometer starts counting on, so the page can start a stage at the
          instant the co-driver's own stopwatch would have, armed or not. The file cannot give it:
          a file opens 2 s after the car holds GPX_MOVE_KMH, and the launch ring keeps one fix a
          second, so the first recorded speed of a real launch is already 4-8 mph.
     sw0  StageTrigger started (ARMED -> RUNNING), with the UTC of the fix it started on.
     sw1  StageTrigger paused, with the elapsed milliseconds the pill froze on. That number is
          what the co-driver read, so the page shows it unchanged instead of recomputing it.
   A mark carries an absolute value, so it may be written late (the next point may be seconds
   away under poor HDOP) without losing anything.

   WHY A FIELD AND NOT A POINT — the pending buffer (GPX_PEND_BYTES 1536) holds three worst-case
   points. A launch already writes three: the two ring fixes and the current one. A fourth would
   be dropped. And a point stamped earlier than the ring fixes in front of it would run time
   backwards in the file.
   WHY ONE PER POINT — a worst-case point is 432 B and GPX_POINT_MAX is 512. One mark (51 B at
   most) fits; three would not, and gpxLoggerFix() drops an oversized point silently.

   Threading: every function here is called from the task that calls gpxLoggerFix() (gpsTask, or
   the sim task in the simulator build). Requests from the UI task reach it as volatile flags in
   gpx_logger.cpp, the same way the TRIP mark does (v1.5.4 BUG FIX 3). */
#pragma once
#include "gpx_format.h"
#ifdef __cplusplus
extern "C" {
#endif

#define GPX_GO_REST_MS 1000u   /* the gate must have been false this long for its next rise to be a launch */
#define GPX_GO_GAP_MS 1000u    /* gate not evaluated for longer than this: its history is unknown again */
#define GPX_GO_STALE_MS 60000u /* a launch mark nothing has carried for this long is dropped, not written */
#define GPX_GO_FALSE_CAP_MS 600000u

typedef struct {
  bool hist;          /* prev / prev_ms / false_ms describe an unbroken run of evaluated epochs */
  bool prev;          /* gate at the previous evaluated epoch */
  uint32_t prev_ms;
  uint32_t false_ms;  /* how long the gate has been continuously false, up to the previous epoch */
  bool go; gpx_utc_t go_t; uint32_t go_ms;
  bool sw0; gpx_utc_t sw0_t;
  bool sw1; uint32_t sw1_ms;
  uint32_t n_go, n_sw0, n_sw1, n_stale;
} gpx_marks_t;

void gpx_marks_init(gpx_marks_t *m);
/* Logging stopped (no card, logging off, no UTC, firmware upload): nothing pending survives and
   the gate history starts again. */
void gpx_marks_reset(gpx_marks_t *m);
/* A new file was asked for (TRIP / TOTAL / factory reset). Only a pending PAUSE is dropped: it
   belongs to the stage that just ended. A pending launch or stopwatch start is kept, because a
   reset pressed in the two seconds after the car moves off must not cost the new stage its start. */
void gpx_marks_newfile(gpx_marks_t *m);
/* One epoch in which the MIN SPEED gate was evaluated. t is that fix's UTC. A rise after
   GPX_GO_REST_MS of false becomes the pending launch mark, replacing one not yet written: the
   newest launch is the one the next written point belongs to. */
void gpx_marks_gate(gpx_marks_t *m, bool gate, uint32_t now_ms, const gpx_utc_t *t);
void gpx_marks_sw_start(gpx_marks_t *m, const gpx_utc_t *t);
void gpx_marks_sw_pause(gpx_marks_t *m, uint32_t elapsed_ms);
/* The mark the point about to be written should carry: sets p->mk (and mk_t or mk_ms) and
   returns it, GPX_MK_NONE when nothing is pending. Oldest kind first: go, sw0, sw1. Does NOT
   consume it — call gpx_marks_pop() once the point is really queued, so a dropped point cannot
   take its mark with it. */
uint8_t gpx_marks_peek(gpx_marks_t *m, gpx_point_t *p, uint32_t now_ms);
void gpx_marks_pop(gpx_marks_t *m, uint8_t kind);

#ifdef __cplusplus
}
#endif
