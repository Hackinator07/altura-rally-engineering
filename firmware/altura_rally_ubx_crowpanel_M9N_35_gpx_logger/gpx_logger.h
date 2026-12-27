// gpx_logger.h — Altura Rally Computer, 3.5" M9N: GPX-logger variant glue (v1.0.43-M9N-35 CHANGE 1).
// Compiled into every build; everything inside is empty unless ALTURA_GPX_LOGGER is defined,
// which only the generated altura_rally_ubx_crowpanel_M9N_35_gpx_logger folder does (build_opt.h).
// Phase 1: SD mount, AP-only hotspot, web server task, heap trace. See PLAN.md in that folder.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <freertos/FreeRTOS.h> /* v1.1.16-M9N-35 CHANGE 1 — TaskHandle_t for gpxLoggerTaskHandles(); this header
                                  is included before Arduino.h in gpx_logger.cpp, so it brings its own */
#include <freertos/task.h>     /* v1.1.16-M9N-35 CHANGE 1 */

#ifdef ALTURA_GPX_LOGGER
/* Call once at the end of setup(), after the UI is built: mounts the card, starts the hotspot and
   the web server task, prints one [GPX] heap line per step on Serial. */
void gpxLoggerBegin(const char *creator); /* creator = the GPX creator attribute, e.g. "Altura v1.0.48-M9N-35-GPX" */
/* One "[GPX] <tag> | int free ..." line on Serial (v1.0.45-M9N-35 CHANGE 1 — setup() trace). */
void gpxHeapTrace(const char *tag);
#ifdef ALTURA_MEMDIAG
void alturaMemCycStart(void); /* v1.1.31-M9N-35 CHANGE 2 — defined in the .ino; started by the "X" command */
#endif
/* v1.1.16-M9N-35 CHANGE 1 — handles for the stack high-water figures on the 10 s [GPX] line. The sketch calls
   this once from setup() after creating gpsTask: GPS and FLUSH as captured at creation (FLUSH may be NULL when
   the DMA fallback is in use — printed as 0), loopTask via xTaskGetCurrentTaskHandle() (setup() runs in it).
   GPXWEB and GPXWR are captured inside gpx_logger.cpp. */
void gpxLoggerTaskHandles(TaskHandle_t gps, TaskHandle_t flush, TaskHandle_t loopTask);
/* Hotspot on/off (v1.0.46-M9N-35 CHANGE 2). On: BLE shut down, AP + web server up. Off: saves the setting off and
   restarts the unit (v1.0.50-M9N-35 CHANGE 2: Wi-Fi keeps ~19 KB after it is stopped); does not return. */
void gpxHotspotSet(bool on);
bool gpxHotspotOn(void);
const char *gpxApPass(void); /* v1.0.49-M9N-35 CHANGE 2 */
/* Provided by the sketch (.ino): bench mute of the driver-display link sentences (v1.0.49-M9N-35 CHANGE 3). */
void gpxLinkMuteSet(bool on);
bool gpxLinkMuted(void);
/* Provided by the sketch (.ino): full BLE shutdown / restart. */
void gpxBleOff(void);
void gpxBleOn(void);
/* Provided by the sketch: full-screen RESTARTING panel, painted before ESP.restart(). (v1.1.22-M9N-35 CHANGE 1) */
void gpxRestartShield(void);
/* v1.0.92-M9N-35 CHANGE 5 — gpxWifiSettingSave() removed with NVS "wifi_on" (nothing read it). */
/* Provided by the sketch: swap to the smaller hotspot draw buffer. (v1.0.54-M9N-35 CHANGE 1) */
void gpxDrawBufSmall(void);
/* Provided by the sketch: name of the screen shown ("MAIN", "GPX LOG" ...). (v1.0.58-M9N-35 CHANGE 4) */
const char *gpxScreenName(void);
/* ---- phase 2: GPX logger (v1.0.48-M9N-35 CHANGE 1) ---- */
/* One accepted GPS fix from gpsTask (core 0). lat/lon 1e-7 deg; speed km/h; distances km; utc from the
   PVT date/time and nano (-1e9..1e9, see gpx_utc_from_pvt). Decides, formats and queues the point; never touches the card. */
void gpxLoggerFix(int32_t lat_e7, int32_t lon_e7, float alt_m, float spd_kmh, float hdg_deg, float hdgacc_deg, uint8_t sats, float hdop,
                  uint8_t fix_type, float vdop, float pdop, /* v1.6.0-35-M9N GPX1.1-STD — NAV-PVT fixType and NAV-DOP vDOP/pDOP for GPX <fix>/<vdop>/<pdop> */
                  float sacc_kmh, uint16_t year, uint8_t mon, uint8_t day, uint8_t hh, uint8_t mm, uint8_t ss, int32_t nano,
                  double trip_km, double total_km, uint32_t now_ms); /* v1.0.64-M9N-35 CHANGE 1 — sacc_kmh added; v1.1.14-M9N-35 CHANGE 2 — hdgacc_deg added */
/* Close the current file (next point opens a new one): called on TOTAL reset and factory reset. */
void gpxLoggerNewFile(void);
/* v1.0.64-M9N-35 CHANGE 6 — TRIP was zeroed: new segment, first point marked (stage start). */
void gpxLoggerTripMark(void);
/* v1.5.5-35-M9N CHANGE 1 — stage marks, written into the track as <altura:mk> (gpx_marks.h).
   gpxLoggerGate(): once per epoch in which the sketch evaluates its MIN SPEED motion gate, BEFORE
   that epoch's gpxLoggerFix(), from the same task. gpxLoggerSwStart(): StageTrigger went
   ARMED -> RUNNING on this epoch, same task, same rule. gpxLoggerSwPause(): StageTrigger was
   paused with this elapsed time on the pill; any task. All three only set a flag. */
void gpxLoggerGate(bool moving);
void gpxLoggerSwStart(void);
void gpxLoggerSwPause(uint32_t elapsed_ms);
/* v1.0.64-M9N-35 CHANGE 2 — logging on/off; off and locked without a card, back on by itself when one returns. */
void gpxLoggingSet(bool on);
bool gpxLoggingOn(void);
/* v1.0.88-M9N-35 CHANGE 3 — true while the card is below the free-space floor: logging is off until rides are deleted. */
bool gpxCardIsFull(void);
/* Short status for the GPS screen LOG: row — "NO CARD", "WAIT FIX", "REC 1234", "SD ERR". */
void gpxLoggerStatus(char *buf, size_t n);
/* From loop(): serial commands (L list files, S status) and a 10 s "[GPX]" status line. */
void gpxLoggerLoop(void);
/* ---- phase 3: acceleration timer (v1.0.49-M9N-35 CHANGE 1) ---- */
typedef struct {
  uint8_t phase;          /* 0 IDLE (stand still to arm), 1 ARMED, 2 RUNNING, 3 DONE */
  bool fix_ok, mph, has_last, aborted, low_rate, grade_valid;
  float elapsed_s, speed_kmh, vmax_kmh, grade_pct;
  uint8_t n;
  const char *label[6];
  float last[6], best[6], v_at[6]; /* seconds (< 0 none); v_at = km/h at a distance target */
  uint32_t runs;
} gpx_acc_view_t;
/* Every GPS epoch from gpsTask: GNSS time of week (ms), speed km/h, fix good enough to time, rate Hz, altitude. */
void gpxAccelFeed(uint32_t itow, float kmh, bool ok, float rate_hz, float alt_m, bool alt_ok,
                  uint16_t year, uint8_t mon, uint8_t day, uint8_t hh, uint8_t mm, uint8_t ss, int32_t nano);
void gpxAccelSetUnit(bool kmh);   /* mph or km/h target set; applied on the next epoch (v1.1.27-M9N-35 CHANGE 2: gpxAccelView() shows it at once) */
void gpxAccelView(gpx_acc_view_t *v);
void gpxAccelClearBest(void);
/* v1.0.91-M9N-35 CHANGE 3 — the runs finished since power-on, newest first (for the TIMER screen's list). */
typedef struct {
  bool mph, has_time, aborted, low_rate;
  uint8_t hh, mm, ss;      /* UTC of the run's end, when the receiver had time */
  float t[6];              /* seconds per target of the set the run was timed with; < 0 = not reached */
  float vmax_kmh;
} gpx_acc_run_t;
uint8_t gpxAccelRecent(gpx_acc_run_t *out, uint8_t max);
const char *gpxAccelLabel(bool mph, uint8_t i); /* v1.1.27-M9N-35 CHANGE 1 — target label in the mph or km/h set */
/* Provided by the sketch: print the crash record on Serial (the B command). (v1.0.91-M9N-35 CHANGE 2) */
void gpxCrashPrint(void);
/* ---- phases 5-7 (v1.0.50-M9N-35 CHANGE 1): phone page, files, firmware upload, restart log ---- */
/* Text shown under "Restart log" on the phone page (reset reason, crash count, last crash record). */
void gpxLoggerSetRestartLog(const char *txt);
/* True when the card mounted at boot. */
bool gpxSdOk(void);
/* v1.0.57-M9N-35 CHANGE 1 — mount a card put in after power-on (loop task; GPX LOG screen opened). */
void gpxSdRetry(void);
void gpxCardWatchNudge(void); /* v1.0.97-M9N-35 CHANGE 1 — non-blocking replacement for the UI-path gpxSdRetry() */
/* v1.0.57-M9N-35 CHANGE 2 — card free / total MB as last counted by the writer task; false = no card, tot 0 = not counted yet. */
bool gpxCardInfo(uint32_t *free_mb, uint32_t *tot_mb);
/* v1.0.57-M9N-35 CHANGE 5 — new hotspot password (factory reset). */
void gpxApPassReset(void);
void svcSerialCmd(const char *arg); /* v1.7.0-35-M9N CHANGE 1 — in the sketch: the serial "K" command */
/* Hotspot name ("ALTURA-xxxx") and the number of phones joined. */
const char *gpxApSsid(void);
uint8_t gpxApClients(void);
#endif
