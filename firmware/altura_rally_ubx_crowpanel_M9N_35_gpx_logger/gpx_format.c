/* gpx_format.c — see gpx_format.h (v1.0.48-M9N-35 CHANGE 1) */
/* Compiled only into the GPX-logger variant (-DALTURA_GPX_LOGGER) and the PC tests (-DGPX_HOST_TEST). */
#if defined(ALTURA_GPX_LOGGER) || defined(GPX_HOST_TEST)
#include "gpx_format.h"
#include <stdio.h>
#include <string.h>

static uint8_t days_in(uint16_t y, uint8_t m) {
  static const uint8_t d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
  if (m == 2 && ((y % 4 == 0 && y % 100 != 0) || y % 400 == 0)) return 29;
  return (m >= 1 && m <= 12) ? d[m - 1] : 31;
}

void gpx_utc_from_pvt(gpx_utc_t *t, uint16_t year, uint8_t mon, uint8_t day, uint8_t hh, uint8_t mm, uint8_t ss, int32_t nano) {
  t->year = year; t->mon = mon; t->day = day; t->hh = hh; t->mm = mm; t->ss = ss;
  if (nano >= 0) { t->ms = (uint16_t)(nano / 1000000); if (t->ms > 999) t->ms = 999; return; }
  int32_t ms = 1000 + nano / 1000000; /* nano -40e6 -> 960 ms of the previous second */
  if (ms < 0) ms = 0;
  t->ms = (uint16_t)(ms > 999 ? 999 : ms);
  if (t->ss > 0) { t->ss--; return; }
  t->ss = 59;
  if (t->mm > 0) { t->mm--; return; }
  t->mm = 59;
  if (t->hh > 0) { t->hh--; return; }
  t->hh = 23;
  if (t->day > 1) { t->day--; return; }
  if (t->mon > 1) t->mon--; else { t->mon = 12; t->year--; }
  t->day = days_in(t->year, t->mon);
}

int gpx_fmt_utc(char *buf, size_t n, const gpx_utc_t *t) {
  return snprintf(buf, n, "%04u-%02u-%02uT%02u:%02u:%02u.%03uZ", (unsigned)t->year, t->mon, t->day, t->hh, t->mm, t->ss, (unsigned)t->ms);
}

int gpx_fmt_stem(char *buf, size_t n, const gpx_utc_t *t) {
  return snprintf(buf, n, "%04u%02u%02u_%02u%02u%02u", (unsigned)t->year, t->mon, t->day, t->hh, t->mm, t->ss);
}

int gpx_fmt_header(char *buf, size_t n, const char *trackname, const char *creator, const gpx_utc_t *t) {
  char ts[32];
  gpx_fmt_utc(ts, sizeof ts, t);
  return snprintf(buf, n,
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
    "<gpx version=\"1.1\" creator=\"%s\" xmlns=\"http://www.topografix.com/GPX/1/1\""
    " xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v2\"" /* v1.0.57-M9N-35 CHANGE 4 */
    " xmlns:altura=\"https://altura-rally-engineering/gpx/1\">\n"
    "<metadata><time>%s</time></metadata>\n"
    "<trk><name>%s</name><trkseg>\n", creator, ts, trackname);
}

int gpx_fmt_point(char *buf, size_t n, const gpx_point_t *p) {
  char ts[32];
  gpx_fmt_utc(ts, sizeof ts, &p->t);
  /* lat/lon printed from the integer 1e-7 value: no float rounding of the position */
  int32_t la = p->lat_e7, lo = p->lon_e7;
  const char *las = la < 0 ? "-" : "", *los = lo < 0 ? "-" : "";
  uint32_t lau = (uint32_t)(la < 0 ? -(int64_t)la : la), lou = (uint32_t)(lo < 0 ? -(int64_t)lo : lo);
  /* v1.0.64-M9N-35 CHANGE 1 — <type> sits between <time> and <sat> in the GPX 1.1 schema order */
  const char *kind = p->kind == GPX_KIND_STOP ? "<type>stop</type>" : p->kind == GPX_KIND_TRIP0 ? "<type>trip0</type>" :
                       p->kind == GPX_KIND_GAP ? "<type>gap</type>" : "";
  /* v1.0.99-M9N-35 CHANGE 1 — course is rounded first and then folded into 0..359. "%.0f" alone
     printed any heading from 359.5 up as "360", and GPX 1.1 degreesType is minInclusive 0.0 /
     maxExclusive 360.0 (Garmin TrackPointExtension course inherits it), so a validating reader
     rejected the file; about one point in 700 carried one. headMot is a signed field, so a
     negative is folded too. Integer arithmetic: gpx_format.c does not include math.h. */
  long crs = (long)(p->hdg_deg >= 0.0f ? p->hdg_deg + 0.5f : p->hdg_deg - 0.5f);
  crs %= 360; if (crs < 0) crs += 360;
  /* v1.6.0-35-M9N GPX1.1-STD — <fix> enumeration is the GPX fixType ("none" | "2d" | "3d"); the
     firmware normalises NAV-PVT fixType to 0/2/3 (ubxFixType) so no other value reaches here. */
  const char *fixs = p->fix_type == 3 ? "3d" : p->fix_type == 2 ? "2d" : "none";
  /* v1.5.5-35-M9N CHANGE 1 — stage mark, last inside <extensions> beside the other altura fields
     (out-of-schema content inside gpxtpx is what a validating reader rejects, v1.0.99). One element
     for all three kinds, so the page looks up one name per point, not three. */
  char mk[GPX_MK_MAX]; mk[0] = 0;
  if (p->mk == GPX_MK_GO || p->mk == GPX_MK_SW0) {
    char mts[26]; /* the timestamp is 24 characters; 26 keeps the whole field provably inside mk[] */
    gpx_fmt_utc(mts, sizeof mts, &p->mk_t);
    snprintf(mk, sizeof mk, "<altura:mk>%s %s</altura:mk>", p->mk == GPX_MK_GO ? "go" : "sw0", mts);
  } else if (p->mk == GPX_MK_SW1) {
    snprintf(mk, sizeof mk, "<altura:mk>sw1 %lu</altura:mk>", (unsigned long)p->mk_ms);
  }
  return snprintf(buf, n,
    /* v1.0.57-M9N-35 CHANGE 4 — GPX 1.1 <sat> / <hdop> (schema order: ele, time, sat, hdop, extensions) and
       Garmin TrackPointExtension v2 speed (m/s) and course, which Strava and Garmin Connect read; was
       altura:spd_kmh / hdg / sat / hdop. TRIP / TOTAL stay in the altura namespace. */
    /* v1.6.0-35-M9N GPX1.1-STD — <fix>, <vdop>, <pdop> are standard wptType accuracy elements; the GPX 1.1
       schema fixes their order as ele, time, type, fix, sat, hdop, vdop, pdop, then extensions. */
    "<trkpt lat=\"%s%lu.%07lu\" lon=\"%s%lu.%07lu\"><ele>%.1f</ele><time>%s</time>%s"
    "<fix>%s</fix><sat>%u</sat><hdop>%.1f</hdop><vdop>%.1f</vdop><pdop>%.1f</pdop>"
    "<extensions><gpxtpx:TrackPointExtension><gpxtpx:speed>%.2f</gpxtpx:speed><gpxtpx:course>%ld</gpxtpx:course></gpxtpx:TrackPointExtension>"
    "<altura:trip_km>%.3f</altura:trip_km><altura:total_km>%.3f</altura:total_km>"
    /* v1.1.14-M9N-35 CHANGE 2 — NAV-PVT headAcc, so a reader can tell how far to trust gpxtpx:course: headMot is
       a velocity-vector heading and its accuracy collapses as speed does. altura namespace, not gpxtpx: the Garmin
       TrackPointExtension v2 schema has no accuracy element, and v1.0.99 showed a validating reader rejects
       out-of-schema content there. */
    "<altura:hdg_acc>%.1f</altura:hdg_acc>%s</extensions></trkpt>\n", /* v1.5.5-35-M9N CHANGE 1 — %s: the stage mark, usually empty */
    las, (unsigned long)(lau / 10000000u), (unsigned long)(lau % 10000000u),
    los, (unsigned long)(lou / 10000000u), (unsigned long)(lou % 10000000u),
    (double)p->alt_m, ts, kind, fixs, (unsigned)p->sats, (double)p->hdop, (double)p->vdop, (double)p->pdop, (double)p->spd_kmh / 3.6, crs,
    p->trip_km, p->total_km, (double)p->hdgacc_deg, mk);
}

void gpx_pending_init(gpx_pending_t *p, char *buf, size_t cap) {
  p->buf = buf; p->cap = cap; p->len = 0; p->points = 0; p->dropped = 0;
  p->has_split = false; p->split = 0; p->split_points = 0; p->split_stem[0] = 0; /* v1.0.64-M9N-35 CHANGE 1 */
}
bool gpx_pending_add(gpx_pending_t *p, const char *s, size_t n) {
  if (p->len + n > p->cap) { p->dropped++; return false; }
  memcpy(p->buf + p->len, s, n);
  p->len += n;
  return true;
}
/* v1.0.74-M9N-35 BUG FIX 3 — points is cleared here too. It used to be left to the caller, so every one
   of the seven call sites carried its own "x.points = 0" and v1.0.66-M9N-35 CHANGE 4 was a site that had
   been missed. A count that outlives the bytes it counts has no other use. */
void gpx_pending_clear(gpx_pending_t *p) { p->len = 0; p->points = 0; p->has_split = false; p->split = 0; p->split_points = 0; } /* v1.0.64: split cleared too */
bool gpx_pending_mark_split(gpx_pending_t *p, const char *stem) { /* v1.0.64-M9N-35 CHANGE 1 */
  if (p->has_split) return false;
  p->has_split = true; p->split = p->len; p->split_points = p->points;
  snprintf(p->split_stem, sizeof p->split_stem, "%s", stem);
  return true;
}
#endif /* ALTURA_GPX_LOGGER || GPX_HOST_TEST */
