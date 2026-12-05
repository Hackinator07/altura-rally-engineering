/* tests/test_gpx.c — PC tests for gpx_decide.c and gpx_format.c (v1.0.48-M9N-35 CHANGE 1; decider tests rewritten v1.0.64-M9N-35 CHANGE 1).
   Build & run from the sketch folder:  gcc -std=c11 -DGPX_HOST_TEST -Wall -Wextra -O1 -fsanitize=address,undefined \
     -I. tests/test_gpx.c gpx_decide.c gpx_format.c -lm -o /tmp/test_gpx && /tmp/test_gpx
   The Arduino IDE ignores this folder (only src/ is compiled recursively). */
#include "../gpx_decide.h"
#include "../gpx_format.h"
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>

static int fails = 0, checks = 0;
#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); } } while (0)

/* Madison, WI area: 1 deg lat = 111.2 km -> 1e-7 deg = 1.112 cm; 1 m north = +90 e7, 5 m = +450 */
#define LAT0 430730000
#define LON0 -893840000

static void test_dist(void) {
  double d = gpx_dist_m(LAT0, LON0, LAT0 + 450, LON0);
  CHECK(fabs(d - 5.0) < 0.01);
  CHECK(gpx_dist_m(LAT0, LON0, LAT0, LON0) == 0.0);
  /* 1 deg of longitude at 43.07 N ~ 81.3 km */
  double dl = gpx_dist_m(LAT0, LON0, LAT0, LON0 + 10000000);
  CHECK(fabs(dl - 81300.0) < 200.0);
}

/* ---- v1.0.64-M9N-35 CHANGE 1 — moving / stopped decider ---- */
typedef struct { int writes, starts, stops, segs, files, trip0; double lat; uint32_t t; } sim_t;
static void sim_count(sim_t *s, uint8_t f) {
  if (f & GPX_F_WRITE) s->writes++;
  if (f & GPX_F_START) s->starts++;
  if (f & GPX_F_STOP) s->stops++;
  if ((f & GPX_F_NEWSEG) && !(f & GPX_F_NEWFILE)) s->segs++;
  if (f & GPX_F_NEWFILE) s->files++;
  if (f & GPX_F_TRIP0) s->trip0++;
}
/* drive north at 10 Hz, speed ramping linearly from v0 to v1 km/h over dur_ms */
static void sim_drive(gpx_decide_t *d, sim_t *s, uint32_t dur_ms, float v0, float v1) {
  for (uint32_t e = 0; e < dur_ms; e += 100) {
    float v = v0 + (v1 - v0) * (float)e / (float)dur_ms;
    s->lat += v / 3.6 * 0.1 * 89.93; /* 1 m north = 89.93 e7 */
    s->t += 100;
    sim_count(s, gpx_decide(d, LAT0 + (int32_t)s->lat, LON0, s->t, v, 0.3f, 0.8f, 16));
  }
}
static void sim_wait(gpx_decide_t *d, sim_t *s, uint32_t dur_ms) {
  for (uint32_t e = 0; e < dur_ms; e += 100) { s->t += 100; sim_count(s, gpx_decide(d, LAT0 + (int32_t)s->lat, LON0, s->t, 0.1f, 0.3f, 0.8f, 16)); }
}

static uint32_t rnd_state = 12345;
static float rnd01(void) { rnd_state = rnd_state * 1103515245u + 12345u; return (float)((rnd_state >> 8) & 0xFFFF) / 65535.0f; }

static void test_quality(void) {
  gpx_decide_t d; gpx_decide_init(&d);
  CHECK(gpx_decide(&d, LAT0, LON0, 1000, 50, 0.3f, 4.1f, 9) == 0);
  CHECK(gpx_decide(&d, LAT0, LON0, 1000, 50, 0.3f, 2.0f, 3) == 0);
  CHECK(d.n_quality == 2 && !d.have_fix);
  CHECK(gpx_decide(&d, LAT0, LON0, 1100, 0, 0.3f, 4.0f, 4) == GPX_F_QOK);
}

/* Garage: no sky view, speed noise up to 6 km/h with a poor speed accuracy, position wandering +-15 m, 30 min */
static void test_garage_noise(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  for (uint32_t t = 100; t <= 30u * 60u * 1000u; t += 100) {
    float v = rnd01() * 6.0f, sacc = 1.5f + rnd01() * 2.0f;
    int32_t dl = (int32_t)((rnd01() - 0.5f) * 30.0f * 89.93f), dn = (int32_t)((rnd01() - 0.5f) * 30.0f * 123.0f);
    sim_count(&s, gpx_decide(&d, LAT0 + dl, LON0 + dn, t, v, sacc, 3.5f, 6));
  }
  CHECK(s.writes == 0 && s.starts == 0);
  /* the same noise with a good speed accuracy reading: random speeds never hold >= 5 km/h for 2 s */
  gpx_decide_init(&d); memset(&s, 0, sizeof s);
  for (uint32_t t = 100; t <= 30u * 60u * 1000u; t += 100) {
    float v = rnd01() * 6.0f;
    sim_count(&s, gpx_decide(&d, LAT0 + (int32_t)((rnd01() - 0.5f) * 1350.0f), LON0, t, v, 0.5f, 2.0f, 10));
  }
  CHECK(s.writes == 0);
}

/* Outdoor, clear sky, parked: speed < 1.5 km/h, drift +-3 m, 1 hour */
static void test_outdoor_static(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  for (uint32_t t = 100; t <= 3600u * 1000u; t += 100)
    sim_count(&s, gpx_decide(&d, LAT0 + (int32_t)((rnd01() - 0.5f) * 540.0f), LON0, t, rnd01() * 1.5f, 0.3f, 0.7f, 18));
  CHECK(s.writes == 0 && d.n_still > 0);
}

/* Wheel-spin / creep that stays within 10 m of the stop: not a start */
static void test_creep(void) {
  gpx_decide_t d; gpx_decide_init(&d);
  CHECK(gpx_decide(&d, LAT0, LON0, 1000, 0, 0.3f, 0.8f, 12) == GPX_F_QOK);
  uint8_t any = 0;
  for (uint32_t t = 1100; t <= 6000; t += 100) any |= gpx_decide(&d, LAT0 + 700, LON0, t, 6.0f, 0.3f, 0.8f, 12); /* 7.8 m away, 5 s */
  CHECK(!(any & GPX_F_WRITE) && !d.moving);
  /* 6 km/h with sAcc 2.5 km/h: speed below 3 x sAcc is not trusted */
  gpx_decide_init(&d);
  any = 0;
  for (uint32_t t = 100; t <= 6000; t += 100) any |= gpx_decide(&d, LAT0 + (int32_t)t, LON0, t, 6.0f, 2.5f, 0.8f, 12);
  CHECK(!(any & GPX_F_WRITE));
}

/* Standing start: STOPPED for 30 s, launch to 120 km/h; START comes once, after 2 s, and starts the first segment */
static void test_start_and_rate(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 30000);
  CHECK(s.writes == 0);
  uint8_t f = 0; uint32_t t_start = 0;
  for (uint32_t e = 0; e < 3000 && !(f & GPX_F_START); e += 100) {
    float v = 40.0f * (float)e / 1000.0f; /* 0 -> 120 km/h in 3 s */
    s.lat += v / 3.6 * 0.1 * 89.93; s.t += 100;
    f = gpx_decide(&d, LAT0 + (int32_t)s.lat, LON0, s.t, v, 0.3f, 0.8f, 16);
    t_start = e;
  }
  CHECK((f & (GPX_F_START | GPX_F_WRITE | GPX_F_NEWSEG)) == (GPX_F_START | GPX_F_WRITE | GPX_F_NEWSEG));
  CHECK(!(f & GPX_F_NEWFILE) && d.moving && d.n_start == 1);
  CHECK(t_start >= 2000 && t_start <= 2300); /* candidate from 5 km/h (0.125 s) + 2 s */
  /* 120 km/h = 33 m/s at 10 Hz: 3.3 m per fix; the 5 / s cap keeps it to one point every 200 ms */
  memset(&s, 0, sizeof s); s.lat = (double)(d.last_lat_e7 - LAT0); s.t = d.last_ms;
  sim_drive(&d, &s, 10000, 120, 120);
  CHECK(s.writes == 50 && s.segs == 0 && d.n_rate > 0);
  /* 30 km/h = 0.83 m per fix: the 3 m spacing rules, not the rate cap */
  memset(&s, 0, sizeof s); s.lat = (double)(d.last_lat_e7 - LAT0); s.t = d.last_ms;
  sim_drive(&d, &s, 12000, 30, 30);
  CHECK(s.writes >= 28 && s.writes <= 32 && d.n_dist > 0); /* v1.0.98-M9N-35 CHANGE 1 — was 17-20
    at 5 m spacing; 100 m now gives a point each 4 fixes (3.3 m), measured 30 */
}

/* Braking to a stop: one STOP point, then nothing while stopped; short stop = same segment */
static void test_stop(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 1000);
  sim_drive(&d, &s, 20000, 60, 60);
  sim_drive(&d, &s, 5000, 60, 0);
  int before = s.writes;
  sim_wait(&d, &s, 10000);
  CHECK(s.stops == 1 && !d.moving);
  CHECK(s.writes == before + 1);
  sim_wait(&d, &s, 5000); /* 15 s stop total */
  CHECK(s.writes == before + 1);
  sim_drive(&d, &s, 10000, 0, 60);
  CHECK(s.starts == 2 && s.segs == 1); /* the first segment only; a 15 s stop does not break it */
}

/* Stop of >= 20 s: new segment; >= 15 min: new file */
static void test_seg_and_file(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 1000);
  sim_drive(&d, &s, 20000, 60, 60); sim_drive(&d, &s, 4000, 60, 0);
  sim_wait(&d, &s, 21000);
  sim_drive(&d, &s, 10000, 0, 60);
  CHECK(s.segs == 2 && s.files == 0);
  sim_drive(&d, &s, 4000, 60, 0);
  sim_wait(&d, &s, 15u * 60u * 1000u);
  sim_drive(&d, &s, 10000, 0, 60);
  CHECK(s.segs == 2 && s.files == 1 && d.n_file == 1);
}

/* Position jumps: one or two are dropped; three in a row are taken as real and start a new segment */
static void test_jump(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 1000);
  sim_drive(&d, &s, 10000, 60, 60);
  int segs = s.segs;
  int32_t la = d.last_lat_e7; uint32_t t = d.last_ms;
  /* 500 m away in 0.3 s at 60 km/h: jump */
  CHECK((gpx_decide(&d, la + 44964, LON0, t + 300, 60, 0.3f, 0.8f, 16) & GPX_F_WRITE) == 0);
  CHECK(d.n_jump == 1 && d.last_lat_e7 == la);
  /* back on track: written, counter reset */
  CHECK(gpx_decide(&d, la + 500, LON0, t + 400, 60, 0.3f, 0.8f, 16) & GPX_F_WRITE);
  CHECK(d.jumps == 0);
  la = d.last_lat_e7; t = d.last_ms;
  CHECK((gpx_decide(&d, la + 44964, LON0, t + 300, 60, 0.3f, 0.8f, 16) & GPX_F_WRITE) == 0);
  CHECK((gpx_decide(&d, la + 45464, LON0, t + 600, 60, 0.3f, 0.8f, 16) & GPX_F_WRITE) == 0);
  uint8_t f = gpx_decide(&d, la + 45964, LON0, t + 900, 60, 0.3f, 0.8f, 16);
  CHECK((f & (GPX_F_WRITE | GPX_F_NEWSEG)) == (GPX_F_WRITE | GPX_F_NEWSEG));
  CHECK(d.n_jump == 4 && d.n_seg == (uint32_t)segs);
  CHECK(f & GPX_F_GAP); /* v1.1.2-M9N-35 CHANGE 1 — the rejected jumps hid real movement */
}

/* A gap in fixes > 5 s while moving: new segment on the next point */
static void test_gap(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 1000);
  sim_drive(&d, &s, 10000, 60, 60);
  s.t += 6000; s.lat += 60 / 3.6 * 6.0 * 89.93; /* tunnel */
  int segs = s.segs;
  sim_drive(&d, &s, 2000, 60, 60);
  CHECK(s.segs == segs + 1 && d.n_jump == 0);
}

/* TRIP reset: the next point starts a new segment and carries the TRIP0 mark; while stopped it waits for the start */
static void test_trip_mark(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 1000);
  sim_drive(&d, &s, 10000, 60, 60);
  gpx_decide_mark_trip(&d);
  int segs = s.segs;
  sim_drive(&d, &s, 1000, 60, 60);
  CHECK(s.trip0 == 1 && s.segs == segs + 1);
  sim_drive(&d, &s, 1000, 60, 60);
  CHECK(s.trip0 == 1);
  /* reset at a stop control: the mark goes on the launch */
  sim_drive(&d, &s, 4000, 60, 0); sim_wait(&d, &s, 5000);
  gpx_decide_mark_trip(&d);
  sim_wait(&d, &s, 5000);
  CHECK(s.trip0 == 1);
  uint8_t all = 0;
  for (uint32_t e = 0; e < 4000; e += 100) {
    float v = 40.0f * (float)e / 1000.0f; s.lat += v / 3.6 * 0.1 * 89.93; s.t += 100;
    uint8_t f = gpx_decide(&d, LAT0 + (int32_t)s.lat, LON0, s.t, v, 0.3f, 0.8f, 16);
    if (f & GPX_F_START) all = f;
  }
  CHECK((all & (GPX_F_START | GPX_F_TRIP0 | GPX_F_NEWSEG)) == (GPX_F_START | GPX_F_TRIP0 | GPX_F_NEWSEG));
}

/* Synthetic LSPR-style Section: service -> transit -> TC -> SS1 (TRIP reset at the start) -> stop control ->
   transit -> refuel -> transit -> TC -> SS2 -> stop control -> transit -> regroup 20 min -> next Section */
static void drive_stage(gpx_decide_t *d, sim_t *s, int km) {
  for (int k = 0; k < km; k++) { sim_drive(d, s, 18000, 120, 120); sim_drive(d, s, 6000, 120, 45); sim_drive(d, s, 6000, 45, 120); }
}
static void stop_for(gpx_decide_t *d, sim_t *s, float from, uint32_t ms) { sim_drive(d, s, 4000, from, 0); sim_wait(d, s, ms); }
static void test_lspr_section(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 5u * 60u * 1000u);                       /* power on in service */
  sim_drive(&d, &s, 5000, 0, 70); sim_drive(&d, &s, 600000, 70, 70);
  stop_for(&d, &s, 70, 120000);                              /* TC: 2 min -> segment */
  sim_drive(&d, &s, 5000, 0, 20); stop_for(&d, &s, 20, 60000); /* roll to the start line, 1 min */
  gpx_decide_mark_trip(&d);                                  /* TRIP reset at the start */
  sim_wait(&d, &s, 10000);
  sim_drive(&d, &s, 4000, 0, 120); drive_stage(&d, &s, 8);   /* SS1 */
  stop_for(&d, &s, 120, 60000);                              /* stop control 1 min -> segment */
  sim_drive(&d, &s, 5000, 0, 70); sim_drive(&d, &s, 300000, 70, 70);
  stop_for(&d, &s, 70, 300000);                              /* refuel 5 min -> segment */
  sim_drive(&d, &s, 5000, 0, 70); sim_drive(&d, &s, 300000, 70, 70);
  stop_for(&d, &s, 70, 90000);                               /* TC 1.5 min -> segment */
  gpx_decide_mark_trip(&d);
  sim_drive(&d, &s, 4000, 0, 120); drive_stage(&d, &s, 6);   /* SS2 */
  stop_for(&d, &s, 120, 45000);                              /* stop control -> segment */
  sim_drive(&d, &s, 5000, 0, 70); sim_drive(&d, &s, 300000, 70, 70);
  stop_for(&d, &s, 70, 20u * 60u * 1000u);                   /* regroup 20 min -> new file */
  sim_drive(&d, &s, 5000, 0, 70); sim_drive(&d, &s, 60000, 70, 70);
  CHECK(s.files == 1);
  /* segments: first + after TC, start line, stop control, refuel, TC, stop control = 7; the regroup makes the file */
  CHECK(s.segs == 7);
  CHECK(s.trip0 == 2 && s.starts == 8 && s.stops == 7);
}

static void test_format(void) {
  char buf[GPX_POINT_MAX];
  gpx_utc_t t = { 2026, 11, 27, 21, 57, 3, 40 };
  CHECK(gpx_fmt_utc(buf, sizeof buf, &t) == 24 && strcmp(buf, "2026-11-27T21:57:03.040Z") == 0);
  CHECK(gpx_fmt_stem(buf, sizeof buf, &t) == 15 && strcmp(buf, "20261127_215703") == 0);
  gpx_point_t p = { LAT0, LON0, 262.4f, 98.7f, 271.0f, 0.8f, 17, 12.345, 678.901, t, GPX_KIND_NONE };
  int n = gpx_fmt_point(buf, sizeof buf, &p);
  CHECK(n > 0 && n < GPX_POINT_MAX);
  CHECK(strstr(buf, "lat=\"43.0730000\"") && strstr(buf, "lon=\"-89.3840000\""));
  CHECK(strstr(buf, "<ele>262.4</ele>") && strstr(buf, "<time>2026-11-27T21:57:03.040Z</time>"));
  /* v1.0.57-M9N-35 CHANGE 4 — standard sat / hdop, Garmin speed in m/s (98.7 km/h = 27.42 m/s) and course */
  CHECK(strstr(buf, "<time>2026-11-27T21:57:03.040Z</time><sat>17</sat><hdop>0.8</hdop><extensions>"));
  CHECK(strstr(buf, "<gpxtpx:TrackPointExtension><gpxtpx:speed>27.42</gpxtpx:speed><gpxtpx:course>271</gpxtpx:course></gpxtpx:TrackPointExtension>"));
  CHECK(!strstr(buf, "altura:spd_kmh") && !strstr(buf, "altura:sat"));
  { /* v1.1.2-M9N-35 CHANGE 1 — <type>gap</type>, still between <time> and <sat> */
    gpx_point_t g = p; g.kind = GPX_KIND_GAP; char c[GPX_POINT_MAX];
    gpx_fmt_point(c, sizeof c, &g);
    CHECK(strstr(c, "<time>2026-11-27T21:57:03.040Z</time><type>gap</type><sat>17</sat>"));
  }
  { /* v1.0.99-M9N-35 CHANGE 1 — course folded into 0..359. GPX 1.1 degreesType is minInclusive
       0.0 / maxExclusive 360.0, so "360" is out of range; "%.0f" produced it for any heading
       from 359.5 up. Rounding a bearing of 359.9 to 0 is correct, not a wrap bug. */
    char c[GPX_POINT_MAX]; gpx_point_t h = p;
    h.hdg_deg = 359.9f; gpx_fmt_point(c, sizeof c, &h); CHECK(strstr(c, "<gpxtpx:course>0</gpxtpx:course>"));
    h.hdg_deg = 359.4f; gpx_fmt_point(c, sizeof c, &h); CHECK(strstr(c, "<gpxtpx:course>359</gpxtpx:course>"));
    h.hdg_deg = 360.0f; gpx_fmt_point(c, sizeof c, &h); CHECK(strstr(c, "<gpxtpx:course>0</gpxtpx:course>"));
    h.hdg_deg = 0.0f;   gpx_fmt_point(c, sizeof c, &h); CHECK(strstr(c, "<gpxtpx:course>0</gpxtpx:course>"));
    h.hdg_deg = -0.4f;  gpx_fmt_point(c, sizeof c, &h); CHECK(strstr(c, "<gpxtpx:course>0</gpxtpx:course>"));
    h.hdg_deg = -1.0f;  gpx_fmt_point(c, sizeof c, &h); CHECK(strstr(c, "<gpxtpx:course>359</gpxtpx:course>"));
    h.hdg_deg = 271.5f; gpx_fmt_point(c, sizeof c, &h); CHECK(strstr(c, "<gpxtpx:course>272</gpxtpx:course>"));
  }
  { /* the longest point still fits with the segment break in front */
    gpx_point_t w = { -899999999, -1799999999, -1234.5f, 399.9f, 359.9f, 99.9f, 99, 99999.999, 999999.999, t, GPX_KIND_NONE };
    char big[600]; int m = gpx_fmt_point(big, sizeof big, &w);
    CHECK(m > 0 && m + (int)sizeof(GPX_SEGBREAK) - 1 < GPX_POINT_MAX);
  }
  CHECK(strstr(buf, "<altura:trip_km>12.345</altura:trip_km>") && strstr(buf, "<altura:total_km>678.901</altura:total_km>"));
  CHECK(buf[n - 1] == '\n' && strstr(buf, "</trkpt>\n"));
  /* small negative values keep the sign and the leading zeros */
  gpx_point_t q = p; q.lat_e7 = -5; q.lon_e7 = 1234567;
  gpx_fmt_point(buf, sizeof buf, &q);
  CHECK(strstr(buf, "lat=\"-0.0000005\"") && strstr(buf, "lon=\"0.1234567\""));
  char hdr[512];
  n = gpx_fmt_header(hdr, sizeof hdr, "20261127_215703", "Altura v1.0.48-M9N-35-GPX", &t);
  CHECK(n > 0 && n < (int)sizeof hdr);
  CHECK(strstr(hdr, "<?xml") == hdr && strstr(hdr, "<gpx version=\"1.1\"") && strstr(hdr, "xmlns:altura=") && strstr(hdr, "xmlns:gpxtpx=\"http://www.garmin.com/xmlschemas/TrackPointExtension/v2\""));
  CHECK(strstr(hdr, "<trk><name>20261127_215703</name><trkseg>\n"));
  CHECK(GPX_TAIL_LEN == 22 && strcmp(GPX_TAIL, "</trkseg></trk></gpx>\n") == 0);
  /* a whole file: header + 2 points + segment break + point + tail must be balanced */
  char file[2048]; size_t len = 0;
  len += gpx_fmt_header(file + len, sizeof file - len, "x", "c", &t);
  len += gpx_fmt_point(file + len, sizeof file - len, &p);
  len += gpx_fmt_point(file + len, sizeof file - len, &p);
  len += snprintf(file + len, sizeof file - len, "%s", GPX_SEGBREAK);
  len += gpx_fmt_point(file + len, sizeof file - len, &p);
  len += snprintf(file + len, sizeof file - len, "%s", GPX_TAIL);
  int open_seg = 0, close_seg = 0, open_pt = 0, close_pt = 0; const char *s;
  for (s = file; (s = strstr(s, "<trkseg>")); s++) open_seg++;
  for (s = file; (s = strstr(s, "</trkseg>")); s++) close_seg++;
  for (s = file; (s = strstr(s, "<trkpt ")); s++) open_pt++;
  for (s = file; (s = strstr(s, "</trkpt>")); s++) close_pt++;
  CHECK(open_seg == 2 && close_seg == 2 && open_pt == 3 && close_pt == 3);
}

static void test_pending(void) {
  char store[64]; gpx_pending_t p; gpx_pending_init(&p, store, sizeof store);
  CHECK(gpx_pending_add(&p, "0123456789", 10) && p.len == 10);
  CHECK(gpx_pending_add(&p, "0123456789012345678901234567890123456789012345678901234", 54) && p.len == 64);
  CHECK(!gpx_pending_add(&p, "x", 1) && p.dropped == 1 && p.len == 64);
  gpx_pending_clear(&p);
  CHECK(p.len == 0 && gpx_pending_add(&p, "x", 1));
}

static void test_utc_pvt(void) {
  gpx_utc_t t; char b[32];
  gpx_utc_from_pvt(&t, 2026, 11, 27, 21, 57, 3, 40000000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-11-27T21:57:03.040Z") == 0);
  gpx_utc_from_pvt(&t, 2026, 11, 27, 21, 57, 3, -40000000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-11-27T21:57:02.960Z") == 0);
  gpx_utc_from_pvt(&t, 2026, 11, 27, 21, 57, 0, -1000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-11-27T21:56:59.999Z") == 0);
  gpx_utc_from_pvt(&t, 2026, 11, 28, 0, 0, 0, -500000000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-11-27T23:59:59.500Z") == 0);
  gpx_utc_from_pvt(&t, 2027, 1, 1, 0, 0, 0, -20000000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-12-31T23:59:59.980Z") == 0);
  gpx_utc_from_pvt(&t, 2028, 3, 1, 0, 0, 0, -20000000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2028-02-29T23:59:59.980Z") == 0);
  gpx_utc_from_pvt(&t, 2026, 3, 1, 0, 0, 0, -20000000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-02-28T23:59:59.980Z") == 0);
  gpx_utc_from_pvt(&t, 2026, 5, 1, 0, 0, 0, -20000000); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-04-30T23:59:59.980Z") == 0);
  gpx_utc_from_pvt(&t, 2026, 1, 1, 0, 0, 5, 999999999); gpx_fmt_utc(b, sizeof b, &t);
  CHECK(strcmp(b, "2026-01-01T00:00:05.999Z") == 0);
}

/* v1.0.64-M9N-35 CHANGE 1 — <type> mark and the pending split marker */
static void test_kind_and_split(void) {
  char buf[GPX_POINT_MAX];
  gpx_utc_t t = { 2026, 11, 27, 21, 57, 3, 40 };
  gpx_point_t p = { LAT0, LON0, 262.4f, 98.7f, 271.0f, 0.8f, 17, 12.345, 678.901, t, GPX_KIND_NONE };
  gpx_fmt_point(buf, sizeof buf, &p);
  CHECK(!strstr(buf, "<type>"));
  p.kind = GPX_KIND_STOP; gpx_fmt_point(buf, sizeof buf, &p);
  CHECK(strstr(buf, "<time>2026-11-27T21:57:03.040Z</time><type>stop</type><sat>17</sat>"));
  p.kind = GPX_KIND_TRIP0; gpx_fmt_point(buf, sizeof buf, &p);
  CHECK(strstr(buf, "</time><type>trip0</type><sat>"));
  char store[64]; gpx_pending_t q; gpx_pending_init(&q, store, sizeof store);
  CHECK(!q.has_split);
  gpx_pending_add(&q, "abc", 3); q.points = 1;
  CHECK(gpx_pending_mark_split(&q, "20261128_101500") && q.has_split && q.split == 3 && q.split_points == 1);
  CHECK(strcmp(q.split_stem, "20261128_101500") == 0);
  CHECK(!gpx_pending_mark_split(&q, "x") && q.split == 3);
  gpx_pending_add(&q, "de", 2);
  CHECK(q.len == 5 && q.split == 3);
  gpx_pending_clear(&q);
  CHECK(!q.has_split && q.len == 0);
}


/* v1.1.2-M9N-35 CHANGE 1 — GPX_F_GAP marks a <trkseg> break that spans movement nobody observed,
   so a reader that flattens segments can at least tell which joins are fictional. A stop does not
   earn the mark: the car was stationary there, so the join across it costs no distance. */
static void test_gap_marker(void) {
  gpx_decide_t d; gpx_decide_init(&d); sim_t s = { 0 };
  sim_wait(&d, &s, 1000);
  sim_drive(&d, &s, 10000, 60, 60);
  int32_t la = d.last_lat_e7; uint32_t t = d.last_ms;
  /* a tunnel: no fixes for 6 s, and the car covers 100 m in the dark */
  uint8_t f = gpx_decide(&d, la + (int32_t)(100.0 * 89.93), LON0, t + 6000, 60, 0.3f, 0.8f, 16);
  CHECK((f & (GPX_F_WRITE | GPX_F_NEWSEG | GPX_F_GAP)) == (GPX_F_WRITE | GPX_F_NEWSEG | GPX_F_GAP));
  /* and it does not leak onto the point after */
  la = d.last_lat_e7; t = d.last_ms;
  f = gpx_decide(&d, la + 500, LON0, t + 400, 60, 0.3f, 0.8f, 16);
  CHECK((f & GPX_F_WRITE) && !(f & GPX_F_GAP) && !(f & GPX_F_NEWSEG));
  /* a stop long enough to break the segment is not a gap */
  gpx_decide_t e; gpx_decide_init(&e); sim_t u = { 0 };
  sim_wait(&e, &u, 1000);
  sim_drive(&e, &u, 10000, 60, 60);
  sim_wait(&e, &u, GPX_SEG_STOP_MS + 5000);
  /* clock from the sim, not from the last written point: that one predates the stop, and a
     backwards t would underflow t - last_fix_ms and look like a fix gap */
  double lb = u.lat; uint32_t tb = u.t; uint8_t g = 0;
  for (uint32_t k = 100; k <= 8000; k += 100) {
    lb += 60 / 3.6 * 0.1 * 89.93;
    g = gpx_decide(&e, LAT0 + (int32_t)lb, LON0, tb + k, 60, 0.3f, 0.8f, 16);
    if (g & GPX_F_WRITE) break;
  }
  CHECK((g & GPX_F_NEWSEG) && !(g & GPX_F_GAP));
}

int main(void) {
  test_utc_pvt(); test_dist(); test_quality(); test_garage_noise(); test_outdoor_static(); test_creep();
  test_start_and_rate(); test_stop(); test_seg_and_file(); test_jump(); test_gap(); test_trip_mark(); test_lspr_section();
  test_gap_marker();
  test_format(); test_pending(); test_kind_and_split();
  printf("%d checks, %d failures\n", checks, fails);
  return fails ? 1 : 0;
}
