/* gpx_format.h — Altura Rally Computer, GPX-logger variant: GPX 1.1 text formatting and the pending
   buffer. Plain C, no I/O; the ESP glue (gpx_logger.cpp) owns the file. (v1.0.48-M9N-35 CHANGE 1)
   File layout kept always valid: header ... points ... GPX_TAIL. Each flush rewrites from the tail
   position: pending points, then the tail again. */
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

typedef struct { uint16_t year; uint8_t mon, day, hh, mm, ss; uint16_t ms; } gpx_utc_t;

typedef struct {
  int32_t lat_e7, lon_e7;
  float alt_m, spd_kmh, hdg_deg, hdop;
  uint8_t sats;
  double trip_km, total_km;
  gpx_utc_t t;
  uint8_t kind; /* v1.0.64-M9N-35 CHANGE 1 — GPX_KIND_*, written as the GPX 1.1 <type> element */
  float hdgacc_deg; /* v1.1.14-M9N-35 CHANGE 2 — NAV-PVT headAcc, deg; written as <altura:hdg_acc>. Last in the
                       struct so the positional initialisers in tests/test_gpx.c keep their meaning. */
  /* v1.5.5-35-M9N CHANGE 1 — stage mark carried by this point, GPX_MK_* (see gpx_marks.h), written as
     <altura:mk>. After hdgacc_deg for the same reason hdgacc_deg is after kind: the positional
     initialisers in tests/test_gpx.c keep their meaning and only gain three values at the end.
     A point built field by field (gpxLoggerFix) MUST set mk itself — it is not zero on the stack. */
  uint8_t mk;
  gpx_utc_t mk_t;  /* GPX_MK_GO, GPX_MK_SW0: the instant */
  uint32_t mk_ms;  /* GPX_MK_SW1: elapsed milliseconds */
  /* v1.6.0-35-M9N GPX1.1-STD — standard GPX 1.1 trkpt accuracy fields, appended last (after mk_ms)
     for the same reason hdgacc_deg and mk were: the positional initialisers in tests/test_gpx.c keep
     their meaning and only gain three values at the end. fix_type is the NAV-PVT fixType (0 none,
     2 = 2D, 3 = 3D), written as the GPX <fix> element (none/2d/3d). vdop/pdop are NAV-DOP vertical and
     position dilution, written as <vdop>/<pdop>; both come from the same NAV-DOP message as hdop and
     share its validity. A point built field by field (gpxLoggerFix) MUST set all three. */
  uint8_t fix_type;
  float vdop, pdop;
} gpx_point_t;

#define GPX_KIND_NONE 0u
#define GPX_KIND_STOP 1u  /* v1.0.64 — where the car stopped */
#define GPX_KIND_TRIP0 2u /* v1.0.64 — first point after a TRIP reset */
#define GPX_KIND_GAP 3u   /* v1.1.2-M9N-35 CHANGE 1 — first point after a break that spans unobserved
                             movement: a fix gap or a jump run, not a stop */

/* v1.5.5-35-M9N CHANGE 1 — stage marks. One per point at most; gpx_marks.h has the why. */
#define GPX_MK_NONE 0u
#define GPX_MK_GO 1u   /* the car passed the MIN SPEED gate after standing; mk_t = UTC of that fix */
#define GPX_MK_SW0 2u  /* StageTrigger started; mk_t = UTC of the fix it started on */
#define GPX_MK_SW1 3u  /* StageTrigger paused; mk_ms = the elapsed time the pill froze on */
#define GPX_MK_MAX 56  /* bytes for the formatted field; the longest is 51, pinned by tests/test_gpx.c */

#define GPX_TAIL "</trkseg></trk></gpx>\n"
#define GPX_TAIL_LEN (sizeof(GPX_TAIL) - 1)
#define GPX_SEGBREAK "</trkseg><trkseg>\n"
#define GPX_POINT_MAX 600 /* v1.0.57-M9N-35 CHANGE 4 — was 384; a point is ~330-380 bytes (Garmin extension); room for the segment break in front.
                             v1.1.14-M9N-35 CHANGE 2 — was 448. <altura:hdg_acc> adds up to 40 B: measured worst case (both hemispheres,
                             six-figure odometer, 99 sats, <type>, widest headAcc) is 432 B, which left 16 B under 448 and gpxLoggerFix
                             drops an oversized point silently. Two of these live on the gpsTask stack at once in the launch path: +128 B.
                             v1.5.5-35-M9N CHANGE 1 — was 512. A stage mark adds at most 51 B, so the worst case is 483 B and
                             501 B with a segment break in front.
                             v1.6.0-35-M9N GPX1.1-STD — bumped 512 -> 600. The three new standard fields add up to 51 B:
                             <fix>none</fix> (15), <vdop>100.0</vdop> (18), <pdop>100.0</pdop> (18). New worst case is 534 B, and
                             552 B with a segment break in front — 48 B of room. The two live gpsTask-stack copies cost +176 B total. */

/* UTC from NAV-PVT fields: u-blox rounds hh:mm:ss to the nearest second and gives nano in
   -1e9..1e9; a negative nano means the true time is before the reported second. Borrows through
   seconds, minutes, hours, days, months and years (leap years) as needed. */
void gpx_utc_from_pvt(gpx_utc_t *t, uint16_t year, uint8_t mon, uint8_t day, uint8_t hh, uint8_t mm, uint8_t ss, int32_t nano);

/* All return the length written (snprintf semantics, truncated if >= n). */
int gpx_fmt_header(char *buf, size_t n, const char *trackname, const char *creator, const gpx_utc_t *t);
int gpx_fmt_point(char *buf, size_t n, const gpx_point_t *p);
int gpx_fmt_utc(char *buf, size_t n, const gpx_utc_t *t); /* 2026-11-27T21:57:03.040Z */
/* Track / file name from the first fix: YYYYMMDD_HHMMSS */
int gpx_fmt_stem(char *buf, size_t n, const gpx_utc_t *t);

/* v1.0.64-M9N-35 CHANGE 1 — split marker: bytes [0, split) go to the open file, the rest to a new file named
   split_stem. The writer appends the first part, closes that file, opens the new one and writes the rest. */
typedef struct {
  char *buf; size_t cap, len; uint32_t points, dropped;
  bool has_split; size_t split; uint32_t split_points; char split_stem[24];
} gpx_pending_t;
void gpx_pending_init(gpx_pending_t *p, char *buf, size_t cap);
/* Appends s[0..n) if it fits; otherwise counts a drop and returns false. */
bool gpx_pending_add(gpx_pending_t *p, const char *s, size_t n);
void gpx_pending_clear(gpx_pending_t *p);
/* v1.0.64 — mark the current end as the split point; false if a split is already pending. */
bool gpx_pending_mark_split(gpx_pending_t *p, const char *stem);

#ifdef __cplusplus
}
#endif
