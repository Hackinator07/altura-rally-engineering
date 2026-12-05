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
} gpx_point_t;

#define GPX_KIND_NONE 0u
#define GPX_KIND_STOP 1u  /* v1.0.64 — where the car stopped */
#define GPX_KIND_TRIP0 2u /* v1.0.64 — first point after a TRIP reset */
#define GPX_KIND_GAP 3u   /* v1.1.2-M9N-35 CHANGE 1 — first point after a break that spans unobserved
                             movement: a fix gap or a jump run, not a stop */

#define GPX_TAIL "</trkseg></trk></gpx>\n"
#define GPX_TAIL_LEN (sizeof(GPX_TAIL) - 1)
#define GPX_SEGBREAK "</trkseg><trkseg>\n"
#define GPX_POINT_MAX 448 /* v1.0.57-M9N-35 CHANGE 4 — was 384; a point is ~330-380 bytes (Garmin extension); room for the segment break in front */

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
