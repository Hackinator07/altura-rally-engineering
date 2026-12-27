// gpx_logger.cpp — Altura Rally Computer, 3.5" M9N: GPX-logger variant glue (v1.0.43-M9N-35 CHANGE 1; v1.0.44-M9N-35 CHANGE 1 hotspot guard; v1.0.46-M9N-35 CHANGE 2 hotspot toggle, BLE off while up; v1.0.47-M9N-35 CHANGE 1 SD/AP sub-step trace, eFuse SSID, max_files 1, web stack 5 KB; v1.0.48-M9N-35 CHANGE 1 phase 2 GPX logger; v1.0.53-M9N-35 CHANGE 2 Wi-Fi driver buffer cap + bench traces).
// Phase 1 only: measure what the full UI + SD + AP-only hotspot + web server leave free, nothing logged yet.
#include "gpx_logger.h"
#ifdef ALTURA_GPX_LOGGER

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <WiFi.h>
#include <WebServer.h>
#include <esp_wifi.h> /* v1.0.53-M9N-35 CHANGE 2 — Wi-Fi driver buffer cap */
#include <esp_heap_caps.h>
#include <esp_random.h> /* v1.0.57-M9N-35 CHANGE 5 — hotspot password */
#include <dirent.h>   /* v1.0.59-M9N-35 CHANGE 1 — folder listing without opening each file */
#include <sys/stat.h>
#include <esp_mac.h> /* v1.0.47-M9N-35 CHANGE 1 — eFuse MAC for the SSID (WiFi.macAddress() is 00.. before Wi-Fi init) */
#include "gpx_decide.h" /* v1.0.48-M9N-35 CHANGE 1 */
#include "gpx_format.h"
#include "gpx_marks.h" /* v1.5.5-35-M9N CHANGE 1 */
#include "accel_timer.h" /* v1.0.49-M9N-35 CHANGE 1 */
#include <Preferences.h>
#include <Update.h>       /* v1.0.50-M9N-35 CHANGE 1 */
#include <esp_ota_ops.h>
#include <esp_image_format.h> /* v1.6.0-35-M9N CHANGE 1 */
#include "sha256_small.h"     /* v1.6.0-35-M9N CHANGE 1 */
#include "web_index.h"

/* SD slot on the CrowPanel 3.5" V2.2: its own bus (VSPI), unused by the display (HSPI) and the GPS (UART). */
#define GPX_SD_SCK 18
#define GPX_SD_MISO 19
#define GPX_SD_MOSI 23
#define GPX_SD_CS 5
#define GPX_SD_HZ 10000000

#define GPX_AP_PASS_FALLBACK "alturarally" /* v1.0.57-M9N-35 CHANGE 5 — only if NVS cannot be opened; was GPX_AP_PASS for every unit */
#define GPX_AP_PASS_LEN 10
#define GPX_WIFI_MIN_FREE 60000 /* v1.0.44-M9N-35 CHANGE 1 — below this the hotspot is not started */
#define GPX_WEB_TASK_STACK 5120 /* v1.0.60-M9N-35 CHANGE 1 — back to 5120: 1,108 B spare at 4096 on v1.0.59 (aim 2 KB); v1.0.54-M9N-35 CHANGE 2 — was 5120; v1.0.47-M9N-35 CHANGE 1 — was 8192 */
static TaskHandle_t gpxWebTaskH = NULL; /* v1.0.54-M9N-35 CHANGE 2 — stack high-water mark on the [GPX] line */
/* v1.1.16-M9N-35 CHANGE 1 — the other four gauges (memory assessment roadmap step 1): GPXWR kept at creation,
   GPS / FLUSH / loopTask passed in by the sketch via gpxLoggerTaskHandles(). Read once per 10 s line only. */
static TaskHandle_t gpxWriterTaskH = NULL, gpxExtGpsH = NULL, gpxExtFlushH = NULL, gpxExtLoopH = NULL;
static unsigned long gpxStackLeft(TaskHandle_t h) { return (unsigned long)(h ? uxTaskGetStackHighWaterMark(h) : 0); }
void gpxLoggerTaskHandles(TaskHandle_t gps, TaskHandle_t flush, TaskHandle_t loopTask) {
  gpxExtGpsH = gps; gpxExtFlushH = flush; gpxExtLoopH = loopTask; /* v1.1.16-M9N-35 CHANGE 1 */
}
#define GPX_WEB_TASK_PRIO 1
#define GPX_WEB_TASK_CORE 0
/* v1.0.53-M9N-35 CHANGE 2 — Wi-Fi driver buffer cap. The core inits the driver with 32 dynamic RX + 32 dynamic TX
   buffers (about 1.6 KB each, taken from the heap as frames arrive) and AMPDU on; a phone loading the page drove
   the heap minimum to 2.4 KB. esp_wifi_init() ignores a second call, so these numbers win when set first. */
#define GPX_WIFI_DYN_RX 8
#define GPX_WIFI_DYN_TX 8 /* v1.0.58-M9N-35 CHANGE 1 — was 16: overlapping ride downloads took the heap minimum to 2.2 KB */

static SPIClass gpxSdSpi(VSPI);

/* ---- phase 2 logger state (v1.0.48-M9N-35 CHANGE 1) ---- */
#define GPX_DIR "/ALTURA"                 /* on the card; the mount point is /sd */
#define GPX_RUNS_DIR GPX_DIR "/runs"       /* v1.0.57-M9N-35 CHANGE 6 — one speed trace per timer run */
#define GPX_MNT "/sd"                     /* v1.0.59-M9N-35 CHANGE 1 — SD mount point, for opendir() / stat() */
#define GPX_PEND_BYTES 1536 /* two of these: gpsTask fills one while the writer empties the other; v1.0.50-M9N-35 CHANGE 2 — was 3072 (RAM for the hotspot) */
#define GPX_FLUSH_MS 2000                 /* longest a point waits in RAM */
#define GPX_FLUSH_FILL (GPX_PEND_BYTES * 6 / 10) /* or earlier when this full */
#define GPX_WRITER_TICK_MS 100u /* v1.6.1-35-M9N BUG FIX 2 — was 250 in gpxWriterTask(). A point is about 440 B, so a buffer holds
                                   three and the fourth arrives 200 ms after the flush mark is passed: the check must come sooner */
#define GPX_TRACE_MS 250u /* v1.6.1-35-M9N BUG FIX 2 — the timer trace keeps the writer's old pace: every drain opens, appends to and
                             closes a file, so at GPX_WRITER_TICK_MS a run would cost the card 10 of those a second, not 4 */
#define GPX_WRITER_STACK 4096
#define GPX_WRITER_PRIO 1
#define GPX_WRITER_CORE 0
enum { GPX_ST_NOCARD = 0, GPX_ST_WAITFIX, GPX_ST_REC, GPX_ST_ERR, GPX_ST_FULL }; /* v1.0.88-M9N-35 CHANGE 3 — GPX_ST_FULL */
/* v1.0.88-M9N-35 CHANGE 2 — one failed card check or one failed write no longer unmounts the card: vibration or a
   contact bounce in a rally car can produce exactly one of those. The watch needs GPX_CARD_MISS_N misses in a row
   (two beats, 10 s), and a flush is retried GPX_WRITE_RETRIES times, GPX_WRITE_RETRY_MS apart, before the card is
   given up. gpxAppend() only advances the tail position once points and tail are both on the card, so a retry
   rewrites from the same place and never duplicates points. */
#define GPX_CARD_MISS_N 2
#define GPX_WRITE_RETRIES 2
#define GPX_WRITE_RETRY_MS 100
static uint8_t gpxCardMiss = 0;
/* v1.0.88-M9N-35 CHANGE 3 — a full card used to become an unmount / remount loop that created an empty file every
   few seconds. Below GPX_CARD_MIN_FREE_MB free the logger stops (CARD FULL, logging off, card still mounted for the
   web page); when space is freed (rides deleted on the page) and the free-space scan sees it, logging resumes by
   itself. 8 MB is about three hours of driving at the 5 Hz point rate. */
#define GPX_CARD_MIN_FREE_MB 8u
static bool gpxCardFull = false;
/* v1.0.88-M9N-35 CHANGE 1 — a power cut, reset or card error between the two writes of a flush leaves a file
   without its closing tags (points are written over the old tail, then the tail again). Nothing repaired such a
   file: Firefox showed nothing, Chrome a partial track, GPX tools rejected it. On every mount the writer task now
   walks /ALTURA once and, for any .gpx that does not end with GPX_TAIL, writes the tail after the last complete
   <trkpt> and blanks whatever was left past it (whitespace after the root element is legal XML). A file with no
   complete point at all is removed. */
static volatile bool gpxRepairReq = false;
#define GPX_REPAIR_WINDOW 1536 /* a flush is at most GPX_FLUSH_FILL (921 B) of points plus the tail */
#define GPX_REPAIR_BATCH 8
static uint8_t gpxRepairBuf[GPX_REPAIR_WINDOW];      /* writer task only */
static char gpxRepairNames[GPX_REPAIR_BATCH][44];    /* writer task only */
static gpx_decide_t gpxDec;
static char gpxBufA[GPX_PEND_BYTES], gpxBufB[GPX_PEND_BYTES];
static gpx_pending_t gpxPend;            /* being filled (gpsTask) */
static gpx_pending_t gpxFlushing;        /* being written (writer task) */
static SemaphoreHandle_t gpxPendMx = NULL, gpxCardMx = NULL;
static bool gpxFileOpen = false, gpxStemSet = false, gpxFirstPointInFile = true; /* gpxFileOpen: the current file exists (v1.0.49-M9N-35: opened per flush, not held open) */
static uint32_t gpxTailPos = 0;
static char gpxStem[20] = "", gpxPath[40] = "";
static volatile bool gpxNewFileReq = false;
/* v1.5.4-35-M9N BUG FIX 3 — the TRIP-reset mark is a request now, not a direct write. The UI task
   called gpx_decide_mark_trip() straight from clearInt_cb(), setting trip_pending / seg_pending in
   gpxDec while gpsTask was inside gpx_decide() reading and clearing those same two flags. A reset
   landing in that window had its mark dropped, so the first point of the new stage lost its TRIP0
   type. The odometer, the new file and the track itself were never affected. gpsTask now consumes
   the request itself, at the top of gpxLoggerFix(), where nothing else is touching gpxDec. */
static volatile bool gpxTripMarkReq = false;
/* v1.5.5-35-M9N CHANGE 1 — stage marks (gpx_marks.h). gpxMarks is touched only by the task that
   calls gpxLoggerFix(). The requests are raised elsewhere and consumed at the top of that call, the
   pattern gpxTripMarkReq set: gpxGateReq and gpxSwStartReq by the same task earlier in the same
   epoch (the sketch's motion gate runs before it hands the fix over), gpxSwPauseReq and
   gpxMarksNewFileReq by the UI task. Each is one naturally aligned scalar; gpxSwPauseMs is written
   before its flag and read after it. */
static gpx_marks_t gpxMarks;
static volatile uint8_t gpxGateReq = 0; /* 0 the gate was not evaluated this epoch, 1 false, 2 true */
static volatile bool gpxSwStartReq = false, gpxSwPauseReq = false, gpxMarksNewFileReq = false;
static volatile uint32_t gpxSwPauseMs = 0;
static volatile uint8_t gpxState = GPX_ST_NOCARD;
static uint32_t gpxFilePoints = 0, gpxFlushCount = 0, gpxWriteErrs = 0, gpxNoTime = 0, gpxLastFlushMs = 0, gpxDrops = 0;
static char gpxCreator[48] = "Altura";

static bool gpxOpenFile(void);
static void gpxOtaModeInit(void); /* v1.6.0-35-M9N CHANGE 1 */
static void gpxCloseFile(void);
static void gpxWriterTask(void *);

/* phase 3 timer state (v1.0.49-M9N-35 CHANGE 1); functions further down */
static acc_state_t gpxAcc;
static portMUX_TYPE gpxAccMux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool gpxAccReady = false, gpxAccClearReq = false;
static volatile int8_t gpxAccUnitReq = -1; /* -1 none, 0 mph, 1 km/h */
static float gpxAccBest[2][ACC_MAX_TARGETS];
static acc_result_t gpxAccLast;
static bool gpxAccHasLast = false, gpxAccOk = false;
static float gpxAccSpeed = 0.0f;
/* v1.0.91-M9N-35 CHANGE 3 — ring of the last runs this boot, filled under gpxAccMux where a run is counted */
#define GPX_RECENT_N 8
static gpx_acc_run_t gpxRecent[GPX_RECENT_N];
static uint8_t gpxRecentN = 0, gpxRecentHead = 0;
static uint32_t gpxAccItow = 0, gpxAccRuns = 0;
static volatile bool gpxAccSavePending = false, gpxAccBestDirty = false;
static acc_result_t gpxAccSaveRes;
static char gpxAccSaveUtc[32];
static bool gpxAccSaveMph = true;

static void gpxAccLoadBest(void);

/* v1.0.57-M9N-35 CHANGE 6 — speed trace of the run in progress: gpsTask adds (ms after the first moving sample,
   km/h) under gpxAccMux; the writer task moves them to GPX_RUNS_DIR/<id>.csv every GPX_TRACE_MS. */
#define GPX_TR_N 64
typedef struct { int32_t ms; float kmh; } gpx_tr_t;
static gpx_tr_t gpxTr[GPX_TR_N];
static volatile uint16_t gpxTrN = 0;
static uint32_t gpxTrDrops = 0;
static char gpxTrId[24] = "";           /* trace being written; "" none */
static volatile bool gpxTrFresh = false; /* the writer creates the file (header) on its next drain */
static volatile bool gpxTrDiscard = false; /* v1.0.58-M9N-35 CHANGE 3 — the writer deletes the trace of an ignored run */
static bool gpxAccDiscarded = false;       /* gpsTask only */
static uint32_t gpxTrP1 = 0, gpxTrLastItow = 0;
static float gpxTrLastKmh = 0.0f;
static uint32_t gpxTrCount = 0; static int32_t gpxTrFirst = 0, gpxTrLast = 0;
static char gpxAccSaveId[24] = "";
static float gpxAccSaveT0 = 0.0f, gpxAccSaveRate = 0.0f;
/* v1.0.61-M9N-35 CHANGE 1 — firmware upload in progress: GPX logging, the timer and the writer's card work pause
   (each flush opens the file: FATFS + stdio buffers on the heap). Found 2026-11-28: an upload took the heap
   minimum to 4.5 KB. Cleared if the upload fails; a good upload restarts the unit. */
static volatile bool gpxOtaBusy = false;
/* v1.0.68-M9N-35 CHANGE 1 — millis() of the last upload event; the writer releases gpxOtaBusy if an upload
   stops making progress, so a client that walks out of range cannot leave logging off until a power cycle. */
static volatile uint32_t gpxOtaAt = 0;
#define GPX_OTA_STALL_MS 60000u
/* v1.0.64-M9N-35 CHANGE 2 — logging on/off (GPX LOG screen). ON whenever a card is present; a card that is
   gone forces it off, and it comes back on by itself when the card returns. Never saved: a power cycle with a
   card always starts logging. */
static volatile bool gpxLogOn = false;
static volatile bool gpxLogWanted = true;  /* what the user last chose; applied when a card is present */
/* v1.0.64-M9N-35 CHANGE 3 — launch ring: while the car is stopped the last GPX_LAUNCH_N fixes are kept, one per
   GPX_LAUNCH_MS. When the decider reports the start of movement (GPX_F_START) they are written in front of the
   first moving point, so a stage launch keeps the 2 s the confirmation window would otherwise swallow. */
/* v1.0.67-M9N-35 CHANGE 1 — sized to the pending buffer, not to taste: a formatted point is 366 B (383 with
   a <type>), so GPX_PEND_BYTES 1536 holds 4. The burst at a launch is the ring plus the current point, so the
   ring is small. It always fits: nothing is added to the pending buffer while the car is stopped, so the
   writer has long since drained it by the time the car moves off. Spacing them GPX_LAUNCH_MS apart instead
   of one per fix keeps the ~2 s of history that 12 fixes at 5 Hz covered.
   v1.0.68-M9N-35 CHANGE 3 — 2, not the 3 of v1.0.67. Measured worst case (both hemispheres, six-figure
   odometer, 99 sats, <type> on the current point): launch point 374 B, current point 393 B, segment break
   18 B, so 3 + 1 came to 1533 B against a 1536 B buffer. Three bytes is luck, not headroom; 2 + 1 is
   1159 B, which leaves room for a whole further point. */
#ifdef ALTURA_SIM
#define GPX_NAME_PREFIX "SIM_" /* v1.0.69-M9N-35 CHANGE 3 */
#else
#define GPX_NAME_PREFIX ""
#endif

#define GPX_LAUNCH_N 2
#define GPX_LAUNCH_MS 1000u
static gpx_point_t gpxLaunch[GPX_LAUNCH_N];
static uint8_t gpxLaunchN = 0, gpxLaunchHead = 0;
static uint32_t gpxLaunchLastMs = 0;
/* v1.0.64-M9N-35 CHANGE 5 — SD presence watch (writer task) */
#define GPX_CARD_WATCH_MS 5000u
static uint32_t gpxCardWatchAt = 0;
static void gpxCardGone(const char *why);
static volatile bool gpxCardReq = true;  /* v1.0.57-M9N-35 CHANGE 2 — writer refreshes the card size / free space */
static volatile uint32_t gpxCardTotMb = 0;
/* v1.0.58-M9N-35 CHANGE 4 — last web request (set in each handler) and the note of the lowest heap point */
static char gpxLastUri[48] = "-";
/* v1.1.13-M9N-35 CHANGE 1 — bumped by GPX_URI(), i.e. once per dispatched handler. The web trace
   gates on this changing rather than on the heap having moved. Written and read on the web task
   only (handlers run inside gpxWeb.handleClient()), so it needs no volatile and no lock. */
static uint32_t gpxUriSeq = 0;
static char gpxLowNote[120] = "";
#define GPX_URI() do { String u_ = gpxWeb.uri(); if (gpxWeb.hasArg("f")) u_ += "?f=" + gpxWeb.arg("f"); snprintf(gpxLastUri, sizeof gpxLastUri, "%s", u_.c_str()); gpxUriSeq++; /* v1.1.13-M9N-35 CHANGE 1 */ } while (0)

static WebServer gpxWeb(80);
static volatile bool gpxSdMounted = false; /* v1.0.57-M9N-35 CHANGE 1 — volatile: gpxSdRetry() mounts from the loop task */
static char gpxPass[16] = GPX_AP_PASS_FALLBACK; /* v1.0.57-M9N-35 CHANGE 5 — room for the 11-character fallback */
static bool gpxApUp = false;
static bool gpxWebStarted = false;
static char gpxSsid[16] = "ALTURA-0000";

static void gpxHeap(const char *tag) {
  Serial.printf("[GPX] %s | int free %lu min %lu largest %lu | psram free %lu\n", tag,
                (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned long)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                (unsigned long)ESP.getFreePsram());
}


static void gpxWebTask(void *) {
  for (;;) {
    if (gpxApUp) {
      uint32_t before = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT); /* v1.0.53-M9N-35 CHANGE 2 — bench trace */
      uint32_t seq0 = gpxUriSeq; /* v1.1.13-M9N-35 CHANGE 1 */
      gpxWeb.handleClient();
      uint32_t after = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
      /* v1.1.13-M9N-35 CHANGE 1 — gate on a handler having actually run, was a >= 512 B heap move.
         handleClient() is a state machine and the task calls it every 2 ms, so one HTTP request
         spans several calls: accept, read, dispatch, close. Only the dispatch updates gpxLastUri,
         so the teardown and next-accept calls were reprinting whichever endpoint ran last whenever
         they happened to move 512 B. That inflated the final request of each cycle and left the
         ones before it correct, which is why the 2026-12-09 trace showed /api/log three times as
         often as /api/status when the page requests them 1:1 (web/index.html loadStatus, one
         setInterval at 5000 ms). The sequence number is exact where the heap delta was a proxy. */
      if (gpxUriSeq != seq0)
        /* v1.1.12-M9N-35 CHANGE 1 — gpxLastUri, was gpxWeb.uri(). This runs after handleClient()
           has returned, and core 4.0.0's WebServer::_handleRequest() ends with _currentUri = "",
           so uri() was always empty here and this line has never once named an endpoint. It read
           "[WEB] last  | free before ..." for its whole life, which is what the 2026-12-07 soak
           log shows on all 83,000-odd lines. gpxLastUri is captured by GPX_URI() inside each
           handler, before that clear, which is why the web UI's "lowest at:" line does report a
           real URI. All nine registered handlers call GPX_URI(). The onNotFound lambda does not,
           so a 404 prints whichever URI came before it rather than the one that 404ed. */
        Serial.printf("[WEB] last %s | free before %lu after %lu min %lu\n", gpxLastUri, (unsigned long)before, (unsigned long)after,
                      (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
    }
    vTaskDelay(pdMS_TO_TICKS(2));
  }
}

/* v1.0.57-M9N-35 CHANGE 5 — hotspot password per unit: 10 letters / digits (no 0 O 1 l I) made on the first boot
   and kept in NVS namespace "gpxw"; gpxApPassReset() (factory reset) makes a new one. */
static void gpxPassLoad(bool fresh) {
  static const char A[] = "abcdefghijkmnpqrstuvwxyz23456789";
  Preferences p;
  if (!p.begin("gpxw", false)) { snprintf(gpxPass, sizeof gpxPass, "%s", GPX_AP_PASS_FALLBACK); return; }
  String cur = fresh ? String() : p.getString("pass", "");
  if (cur.length() == GPX_AP_PASS_LEN) snprintf(gpxPass, sizeof gpxPass, "%s", cur.c_str());
  else {
    for (int i = 0; i < GPX_AP_PASS_LEN; i++) gpxPass[i] = A[esp_random() % (sizeof A - 1)];
    gpxPass[GPX_AP_PASS_LEN] = 0;
    p.putString("pass", gpxPass);
    Serial.println("[GPX] new hotspot password made");
  }
  p.end();
}
void gpxApPassReset(void) { gpxPassLoad(true); }

void gpxLoggerBegin(const char *creator) {
  gpxHeap("ui built");
  snprintf(gpxCreator, sizeof gpxCreator, "%s", creator); /* v1.0.48-M9N-35 CHANGE 1 — GPX creator attribute */
  gpx_decide_init(&gpxDec);
  gpx_pending_init(&gpxPend, gpxBufA, sizeof gpxBufA);
  gpx_pending_init(&gpxFlushing, gpxBufB, sizeof gpxBufB);
  gpxPendMx = xSemaphoreCreateMutex();
  gpxCardMx = xSemaphoreCreateMutex();
  acc_init(&gpxAcc, &ACC_SET_MPH); /* v1.0.49-M9N-35 CHANGE 1 — unit set by gpxAccelSetUnit() from the sketch */
  gpxAccLoadBest();
  gpxAccReady = true;

  gpxOtaModeInit(); /* v1.6.0-35-M9N CHANGE 1 */
  gpxSdSpi.begin(GPX_SD_SCK, GPX_SD_MISO, GPX_SD_MOSI, GPX_SD_CS);
  gpxHeap("sd spi bus"); /* v1.0.47-M9N-35 CHANGE 1 — sub-steps of the 28 KB SD cost */
  gpxSdMounted = SD.begin(GPX_SD_CS, gpxSdSpi, GPX_SD_HZ, "/sd", 1); /* v1.0.47-M9N-35 CHANGE 1 — max_files 5 -> 1 (one GPX file open at a time) */
  if (gpxSdMounted) Serial.printf("[GPX] SD mounted: %llu MB\n", SD.cardSize() >> 20);
  else Serial.println("[GPX] SD: no card or mount failed (logger idle)");
  gpxHeap("sd");
  if (gpxSdMounted) {
    SD.mkdir(GPX_DIR);
    SD.mkdir(GPX_RUNS_DIR); /* v1.0.57-M9N-35 CHANGE 6 */
    gpxState = GPX_ST_WAITFIX;
    gpxLogOn = true; /* v1.0.64-M9N-35 CHANGE 2 — a card at power-on always starts logging */
    gpxRepairReq = true; /* v1.0.88-M9N-35 CHANGE 1 — the writer task closes any file left open by the last power-off */
  }
  gpxCardWatchAt = millis();
  gpxPassLoad(false); /* v1.0.57-M9N-35 CHANGE 5 */
  /* v1.0.48-M9N-35 CHANGE 1; v1.0.49-M9N-35 CHANGE 1 — created without a card too (timer best times go to NVS) */
  xTaskCreatePinnedToCore(gpxWriterTask, "GPXWR", GPX_WRITER_STACK, NULL, GPX_WRITER_PRIO, &gpxWriterTaskH, GPX_WRITER_CORE); /* v1.1.16-M9N-35 CHANGE 1 — handle kept */
  gpxHeap("writer task");

  /* v1.0.49-M9N-35 CHANGE 2 — the hotspot is no longer started here: the sketch restores the WI-FI screen setting */
  {
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP);
    snprintf(gpxSsid, sizeof gpxSsid, "ALTURA-%02X%02X", mac[4], mac[5]);
  }
}


/* ---- phases 5-7: phone page, files, firmware upload, restart log (v1.0.50-M9N-35 CHANGE 1) ---- */
static char gpxRestartLog[480] = "not recorded";
static volatile bool gpxUnitKmh = false;
static uint8_t gpxDlBuf[4096];         /* web task only; v1.0.71-M9N-35 CHANGE 1 — was 1024 */
/* v1.0.70-M9N-35 CHANGE 2 — a 1.1 MB ride downloaded over the hotspot reset the unit (seen
   2026-11-29, and with logging off too, so it is not the writer competing for the card). Log the
   heap through the transfer to tell a steady bleed from one large allocation, and stop before the
   allocator fails somewhere worse: a truncated download is a far better outcome than a reboot. */
#define GPX_DL_HEAP_FLOOR 6144u   /* abort the transfer below this; v1.0.73-M9N-35 BUG FIX 5 — was 8192,
                                     and the unit's own all-time low touched 9468 B during a healthy
                                     1.1 MB download, so 8 kB was close enough to refuse a good one */
#define GPX_DL_HEAP_ENTRY 14336u  /* refuse to start below this; v1.0.71-M9N-35 CHANGE 1 — was 20480,
                                     and a real 1.1 MB transfer starts at about 31 kB, too close */
#define GPX_DL_LOG_EVERY 65536u   /* one heap line per 64 kB sent */
static inline uint32_t gpxHeapFree(void) {
  return (uint32_t)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
/* v1.0.73-M9N-35 BUG FIX 5 — the allocator's own low-water mark, updated on every malloc anywhere.
   Sampling once per chunk misses the troughs between samples: v1.0.71 reported 17400 B lowest while
   the unit had in fact been down to 9468 B. This cannot be reset, so it is read at both ends and the
   pair says whether this transfer set a new low and what it was. */
static inline uint32_t gpxHeapLow(void) {
  return (uint32_t)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
}
static volatile uint32_t gpxCardFreeMb = 0; /* v1.0.57-M9N-35 CHANGE 2 — set by the writer task; was uint64_t */
static uint32_t gpxCardFreeAt = 0;
static bool gpxOtaConfirmed = false;

void gpxLoggerSetRestartLog(const char *txt) { snprintf(gpxRestartLog, sizeof gpxRestartLog, "%s", txt); }

/* File names the page may ask for: letters, digits, _ - . only, ending .gpx or .csv, in GPX_DIR. */
/* v1.0.88-M9N-35 CHANGE 5 — the POST routes (delete a ride, delete all, clear runs, firmware update) had nothing
   that tied a request to the page. A phone on the hotspot that still has mobile data could be sent to a hostile
   page that posts to 192.168.4.1 in the background and empties the card. Every POST now needs the GPX_POST_HDR
   header, which the page's api() adds. A browser will not send a custom header cross-origin without a CORS
   preflight (OPTIONS), and this server answers OPTIONS with 404, so a foreign page cannot get the request through.
   The header is listed with collectHeaders() in gpxHotspotSet() so WebServer keeps it. */
#define GPX_POST_HDR "X-Altura"
static bool gpxPostOk(void) {
  if (gpxWeb.header(GPX_POST_HDR).length()) return true;
  Serial.printf("[GPX] web: POST %s refused (no " GPX_POST_HDR " header)\n", gpxWeb.uri().c_str());
  gpxWeb.send(403, "text/plain", "refused: not from the Altura page");
  return false;
}

static bool gpxNameOk(const String &n) {
  if (n.length() < 5 || n.length() > 40 || n.indexOf("..") >= 0) return false;
  for (size_t i = 0; i < n.length(); i++) {
    char c = n[i];
    if (!(isalnum((unsigned char)c) || c == '_' || c == '-' || c == '.')) return false;
  }
  return n.endsWith(".gpx") || n.endsWith(".csv");
}

static void gpxHandleIndex() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  gpxWeb.sendHeader("Content-Encoding", "gzip");
  gpxWeb.sendHeader("Cache-Control", "no-cache");
  gpxWeb.send_P(200, "text/html", (const char *)WEB_INDEX_GZ, WEB_INDEX_GZ_LEN);
}

/* v1.5.5-35-M9N CHANGE 3 — is there a second app slot to update into? Units with 4 MB of flash (same board, a
   different ESP32-WROVER-B module; found 2026-12-19) take the _gpx_logger_4mb layout, which has one. Asking for the
   "next update partition" is not enough: with a single OTA slot esp_ota_get_next_update_partition() wraps round and
   hands back the slot that is running, and the Update library would then erase and write the firmware that is
   executing. So: a next slot must exist AND must not be the running one. Read once; the table cannot change. */
static bool gpxOtaAvail(void) {
  static int8_t a = -1;
  if (a < 0) {
    const esp_partition_t *run = esp_ota_get_running_partition();
    const esp_partition_t *nxt = esp_ota_get_next_update_partition(NULL);
    a = (run && nxt && nxt->address != run->address) ? 1 : 0;
  }
  return a == 1;
}

/* v1.6.0-35-M9N CHANGE 1 — update over Wi-Fi on a unit with ONE app slot (4 MB flash), by way of the card.
   Such a unit carries a second, small program, altura_35_updater, in a "factory" partition at 0x310000
   (_gpx_logger_4mb/partitions.csv). An upload is saved to the card as /update/new.bin with its length and
   SHA-256 in NVS namespace "altupd"; the bootloader is pointed at the updater and the unit restarts. The
   updater checks the file, copies the running firmware to /update/old.bin, writes the new one into app0 and
   hands back. A new firmware that does not confirm itself (gpxOtaConfirmTick) sends the bootloader back to
   the updater, which puts old.bin back. Proved on a 4 MB bench unit 2026-12-20 (CHANGELOG).
   Mode: GPX_OTA_SLOT two app slots, as before; GPX_OTA_CARD one slot plus a valid updater; GPX_OTA_NONE
   one slot and no updater (USB only, the v1.5.5 behaviour). Worked out once, in gpxLoggerBegin() on the
   loop task: checking the updater image hashes 400 KB of flash and is not for the 5 KB web stack. */
enum { GPX_OTA_NONE = 0, GPX_OTA_SLOT, GPX_OTA_CARD };
#define GPX_UPD_NS "altupd"
#define GPX_UPD_DIR "/update"
#define GPX_UPD_NEW GPX_UPD_DIR "/new.bin"
#define GPX_UPD_MIN_FREE_MB 8u /* new.bin and the updater's old.bin are at most 3 MB each */
static uint8_t gpxOtaModeV = GPX_OTA_NONE;
static const esp_partition_t *gpxUpdPart = NULL;
static volatile uint8_t gpxUpdRes = 0; /* "altupd"/"res": the last card update's result, for the page */
static void gpxOtaModeInit(void) {
  static esp_image_metadata_t meta; /* large: not on a stack */
  if (gpxOtaAvail()) { gpxOtaModeV = GPX_OTA_SLOT; }
  else {
    const esp_partition_t *f = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_FACTORY, NULL);
    if (f) {
      esp_partition_pos_t pos = { f->address, f->size };
      if (esp_image_verify(ESP_IMAGE_VERIFY_SILENT, &pos, &meta) == ESP_OK) { gpxUpdPart = f; gpxOtaModeV = GPX_OTA_CARD; }
    }
  }
  if (gpxOtaModeV == GPX_OTA_CARD) {
    Preferences p;
    if (p.begin(GPX_UPD_NS, true)) { gpxUpdRes = (uint8_t)p.getUInt("res", 0); p.end(); }
  }
  Serial.printf("[GPX] firmware update mode: %s\n", gpxOtaModeV == GPX_OTA_SLOT ? "second slot" : gpxOtaModeV == GPX_OTA_CARD ? "card + updater" : "USB only");
}

static void gpxHandleStatus() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  char st[16];
  gpxLoggerStatus(st, sizeof st);
  const esp_partition_t *run = esp_ota_get_running_partition();
  esp_ota_img_states_t ost = ESP_OTA_IMG_UNDEFINED;
  bool pending = run && esp_ota_get_state_partition(run, &ost) == ESP_OK && ost == ESP_OTA_IMG_PENDING_VERIFY;
  uint64_t cardMb = gpxSdMounted ? gpxCardTotMb : 0; /* v1.0.57-M9N-35 CHANGE 2 — size / free space counted by the writer task (was here, once a minute) */
  char b[600]; /* v1.6.0-35-M9N CHANGE 1 — was 560 */
  snprintf(b, sizeof b,
           "{\"ver\":\"%s\",\"up\":%lu,\"free\":%lu,\"min\":%lu,\"sd\":%s,\"card_mb\":%llu,\"card_free_mb\":%llu,"
           "\"log\":\"%s\",\"file\":\"%s\",\"pts\":%lu,\"drops\":%lu,\"errs\":%lu,\"clients\":%u,\"unit\":\"%s\",\"part\":\"%s\",\"pending\":%s,\"logon\":%s,\"full\":%s,\"ota\":%s,\"otam\":\"%s\",\"upd\":%u}", /* v1.0.88-M9N-35 CHANGE 3 — full; v1.5.5-35-M9N CHANGE 3 — ota; v1.6.0-35-M9N CHANGE 1 — otam, upd */
           gpxCreator, (unsigned long)(millis() / 1000u),
           (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           gpxSdMounted ? "true" : "false", (unsigned long long)cardMb, (unsigned long long)gpxCardFreeMb,
           st, gpxFileOpen ? gpxPath : "", (unsigned long)(gpxFilePoints + gpxPend.points), (unsigned long)gpxDrops,
           (unsigned long)gpxWriteErrs, (unsigned)WiFi.softAPgetStationNum(), gpxUnitKmh ? "kmh" : "mph",
           run ? run->label : "?", pending ? "true" : "false", gpxLogOn ? "true" : "false", gpxCardFull ? "true" : "false", /* v1.0.64-M9N-35 CHANGE 2 */
           gpxOtaModeV != GPX_OTA_NONE ? "true" : "false", /* v1.5.5-35-M9N CHANGE 3; v1.6.0-35-M9N CHANGE 1 — true for a card update too */
           gpxOtaModeV == GPX_OTA_SLOT ? "slot" : gpxOtaModeV == GPX_OTA_CARD ? "card" : "none", (unsigned)gpxUpdRes); /* v1.6.0-35-M9N CHANGE 1 */
  gpxWeb.send(200, "application/json", b);
}

/* v1.0.59-M9N-35 CHANGE 1 — the folder is read with opendir() / readdir() / stat(): no file is opened (each
   File from openNextFile() opened the file: a FATFS handle and a read buffer per file), and the list goes out in
   ~1 KB pieces instead of one small TCP packet per file (each held a Wi-Fi TX buffer). Found 2026-11-28: the
   RIDES list of ~25 files took the heap minimum from 27.5 KB to 1.9 KB and left 932 B of web task stack. */
static char gpxListBuf[1100]; /* web task only */
static size_t gpxListLen = 0;
static void gpxListPut(const char *t) {
  size_t n = strlen(t);
  if (gpxListLen + n >= sizeof gpxListBuf - 1) { gpxWeb.sendContent(gpxListBuf, gpxListLen); gpxListLen = 0; } /* never reached during a batch: see GPX_LIST_BATCH */
  memcpy(gpxListBuf + gpxListLen, t, n);
  gpxListLen += n;
}
static void gpxListFlush(void) { /* v1.0.74-M9N-35 BUG FIX 1 — only ever called with the card mutex free */
  if (!gpxListLen) return;
  gpxWeb.sendContent(gpxListBuf, gpxListLen);
  gpxListLen = 0;
}
/* v1.0.74-M9N-35 BUG FIX 1 — the RIDES list used to hold gpxCardMx across the whole directory walk, and
   gpxListPut() flushes through gpxWeb.sendContent(), so TCP writes to the phone happened with the card
   locked. A client whose window is full, or one that walks out of range, blocked the writer task for as
   long as it took: the pending buffer holds four points, 800 ms at 5 Hz, and then drops them. Same shape
   as the free-space scan v1.0.67 CHANGE 2 moved off the flush path, for the same reason.
   v1.0.74-M9N-35 BUG FIX 2 — and the walk never yielded, so it starved IDLE0 on core 0 exactly as the
   download did before v1.0.71. 400 files kept it under the 5 s watchdog, but only by being capped.
   The walk now runs in batches: entries are collected under the lock, the lock is dropped, and only then
   is anything sent. The directory is reopened per batch and the first `sent` entries skipped, because a
   DIR left open across an unlocked gap could be invalidated by the writer creating a file. GPX_LIST_BATCH
   is sized so one batch can never fill gpxListBuf (8 x 112 = 896 < 1099), which is what keeps
   gpxListPut()'s own flush out of the locked region. */
#define GPX_LIST_BATCH 8
#define GPX_LIST_MAX 400
static void gpxHandleFiles() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  gpxWeb.setContentLength(CONTENT_LENGTH_UNKNOWN);
  gpxWeb.send(200, "application/json", "");
  char b[112];
  gpxListLen = 0;
  /* v1.3.1-35-M9N CHANGE 1 — logon added. "rec" names the OPEN file and says nothing about whether
     logging is on; gpxLoggingSet(false) clears gpxLogOn but deliberately leaves the file open, so the
     RIDES tab went on badging it REC after LOGGING was switched off. The status payload already
     carried logon and the STATUS tab already read it; this puts it on /api/files too so the rides
     list does not depend on a status poll having landed first. */
  snprintf(b, sizeof b, "{\"rec\":\"%s\",\"logon\":%s,\"files\":[",
           gpxFileOpen ? gpxPath : "", gpxLogOn ? "true" : "false");
  gpxListPut(b);
  if (gpxSdMounted) {
    uint16_t sent = 0;
    bool first = true, more = true;
    while (more && sent < GPX_LIST_MAX) {
      gpxListFlush(); /* buffer empty before the lock: a whole batch is guaranteed to fit */
      uint16_t seen = 0, added = 0, taken = 0; /* v1.1.28-M9N-35 BUG FIX 2 — taken: listed or left out, for paging */
      more = false;
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      DIR *dir = opendir(GPX_MNT GPX_DIR);
      if (dir) {
        struct dirent *e;
        while ((e = readdir(dir)) != NULL) {
          if (e->d_type == DT_DIR) continue;
          if (seen++ < sent) continue; /* emitted by an earlier batch */
          if (taken == GPX_LIST_BATCH) { more = true; break; } /* v1.1.28-M9N-35 BUG FIX 2 — was added */
          taken++;
          /* v1.1.28-M9N-35 BUG FIX 2 — a name that cannot go into the JSON as it is (a quote, a backslash,
             a control character) or would not fit the 112-byte entry is left out. Before, it was written
             raw: the list stopped parsing and RIDES and RUNS showed nothing. The unit's own names are short
             and plain, and /dl and /api/del accept only such names (gpxNameOk), so nothing usable is lost.
             The length limit also keeps a whole batch inside gpxListBuf, so nothing is sent with the card
             locked (v1.0.74-M9N-35 BUG FIX 1). */
          {
            bool plain = true; size_t nl = 0;
            for (const char *q = e->d_name; *q; q++, nl++)
              if (*q == '"' || *q == '\\' || (unsigned char)*q < 0x20) plain = false;
            if (!plain || nl > 72) { Serial.printf("[GPX] files: left out an unlistable name (%u chars)\n", (unsigned)nl); continue; }
          }
          char path[80];
          struct stat st;
          snprintf(path, sizeof path, GPX_MNT GPX_DIR "/%s", e->d_name);
          unsigned long sz = stat(path, &st) == 0 ? (unsigned long)st.st_size : 0ul;
          snprintf(b, sizeof b, "%s{\"n\":\"%s\",\"s\":%lu}", first ? "" : ",", e->d_name, sz);
          gpxListPut(b);
          first = false;
          added++;
        }
        closedir(dir);
      }
      xSemaphoreGive(gpxCardMx);
      sent = (uint16_t)(sent + taken); /* v1.1.28-M9N-35 BUG FIX 2 — was added: a left-out name would be met again */
      if (!taken) break;
      vTaskDelay(1); /* BUG FIX 2 — one tick to core 0 between batches */
    }
  }
  gpxListPut("]}");
  gpxListFlush();
  gpxWeb.sendContent("");
}

static void gpxHandleDownload() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  String n = gpxWeb.arg("f");
  if (!gpxNameOk(n)) { gpxWeb.send(400, "text/plain", "bad name"); return; }
  if (!gpxSdMounted) { gpxWeb.send(404, "text/plain", "no card"); return; }
  char path[72];
  bool runsDir = gpxWeb.arg("d") == "runs"; /* v1.0.57-M9N-35 CHANGE 6 — /dl?d=runs&f=<id>.csv: a run's speed trace */
  snprintf(path, sizeof path, "%s/%s", runsDir ? GPX_RUNS_DIR : GPX_DIR, n.c_str());
  /* The file being recorded: send up to the last flushed point, then the closing tags (the file's own
     tail may be overwritten while we read). Other files: as they are. */
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  bool rec = gpxFileOpen && strcmp(path, gpxPath) == 0;
  File f = SD.open(path, FILE_READ);
  size_t size = f ? f.size() : 0;
  bool exists = (bool)f;
  if (f) f.close();
  size_t body = rec ? gpxTailPos : size;
  xSemaphoreGive(gpxCardMx);
  if (!exists) { gpxWeb.send(404, "text/plain", "not found"); return; }
  { /* v1.0.70-M9N-35 CHANGE 2 — too little room to start: say so instead of dying part way */
    uint32_t h = gpxHeapFree();
    if (h < GPX_DL_HEAP_ENTRY) {
      Serial.printf("[DL] refused %s: heap %lu B below entry floor %lu\n", n.c_str(), (unsigned long)h,
                    (unsigned long)GPX_DL_HEAP_ENTRY);
      gpxWeb.send(503, "text/plain", "low memory, try again");
      return;
    }
  }
  if (gpxWeb.hasArg("a")) gpxWeb.sendHeader("Content-Disposition", String("attachment; filename=\"") + n + "\"");
  gpxWeb.setContentLength(body + (rec ? GPX_TAIL_LEN : 0));
  gpxWeb.send(200, n.endsWith(".gpx") ? "application/gpx+xml" : "text/csv", "");
  WiFiClient c = gpxWeb.client();
  size_t off = 0;
  /* v1.0.70-M9N-35 CHANGE 2 — heap through the transfer */
  uint32_t h0 = gpxHeapFree(), hMin = h0, nextLog = GPX_DL_LOG_EVERY, lo0 = gpxHeapLow();
  bool aborted = false;
  Serial.printf("[DL] %s %lu B, heap %lu B at start\n", n.c_str(), (unsigned long)body, (unsigned long)h0);
  while (off < body && c.connected()) {
    size_t want = body - off < sizeof gpxDlBuf ? body - off : sizeof gpxDlBuf, got = 0;
    xSemaphoreTake(gpxCardMx, portMAX_DELAY); /* one chunk at a time: the logger keeps writing in between */
    File g = SD.open(path, FILE_READ);
    if (g && g.seek(off)) got = g.read(gpxDlBuf, want);
    if (g) g.close();
    xSemaphoreGive(gpxCardMx);
    if (!got) break;
    c.write(gpxDlBuf, got);
    off += got;
    /* v1.0.71-M9N-35 CHANGE 1 — one tick to the core. This loop is the whole bug: nothing in
       SD.open/seek/read or a blocking socket write ever blocks long enough to schedule IDLE0, which
       shares core 0 at priority 0 and which the IDF watches on the same 5 s timeout. Measured
       2026-11-29: heap flat at ~30 kB throughout, 64 kB/s, and the abort landed 5.0 s in at
       262 kB — so any file over about 320 kB could never finish in time and always reset the unit,
       while every ride so far had been small enough to slip under it. */
    vTaskDelay(1);
    uint32_t h = gpxHeapFree();
    if (h < hMin) hMin = h;
    if (off >= nextLog) {
      Serial.printf("[DL] %lu/%lu B, heap %lu B (min %lu, start %lu)\n", (unsigned long)off, (unsigned long)body,
                    (unsigned long)h, (unsigned long)hMin, (unsigned long)h0);
      nextLog += GPX_DL_LOG_EVERY;
    }
    if (h < GPX_DL_HEAP_FLOOR) { /* stop while we still can: the client sees a short read, the unit lives */
      Serial.printf("[DL] ABORT at %lu/%lu B: heap %lu B below floor %lu\n", (unsigned long)off,
                    (unsigned long)body, (unsigned long)h, (unsigned long)GPX_DL_HEAP_FLOOR);
      aborted = true;
      c.stop();
      break;
    }
  }
  if (!aborted && rec && off == body) c.write((const uint8_t *)GPX_TAIL, GPX_TAIL_LEN);
  { /* v1.0.73-M9N-35 BUG FIX 5 — sampled low, then the allocator's true one */
    uint32_t lo = gpxHeapLow();
    Serial.printf("[DL] %s %lu/%lu B%s, heap %lu B now, %lu B lowest sampled, all-time low %lu B (%s)\n",
                  aborted ? "aborted" : "done", (unsigned long)off, (unsigned long)body,
                  aborted ? " (ABORTED)" : "", (unsigned long)gpxHeapFree(), (unsigned long)hMin,
                  (unsigned long)lo, lo < lo0 ? "NEW LOW, set by this transfer" : "unchanged by this transfer");
  }
}

/* v1.0.73-M9N-35 BUG FIX 2 — one remove, with the "is this the file being recorded" test inside the
   same mutex hold. gpxHandleDelete() used to read gpxFileOpen and gpxPath from the web task while the
   writer task could be assigning them in gpxOpenFile(): a torn read of gpxPath, and a window between
   the test and SD.remove() in which logging could claim the very file about to be deleted. Both tasks
   now see one consistent answer. *busy distinguishes "refused, still recording" from "not found". */
static bool gpxRemoveGuarded(const char *path, bool *busy) {
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  bool b = gpxFileOpen && strcmp(path, gpxPath) == 0;
  bool ok = !b && gpxSdMounted && SD.remove(path);
  xSemaphoreGive(gpxCardMx);
  if (busy) *busy = b;
  return ok;
}

/* v1.0.57-M9N-35 CHANGE 3 — removes every file in dir for which drop() is true.
   v1.0.73-M9N-35 BUG FIX 1 — a batch per directory scan, not one file per scan. The directory still
   must not change while it is being read, so the names are collected first and deleted afterwards;
   collecting GPX_RM_BATCH of them cuts the scans by that factor, which is what made DELETE ALL crawl
   on a long list (every pass reopened /ALTURA and walked it from the start to find one victim).
   The mutex is now released between the scan and the removes, and taken again per file, so the writer
   is never locked out for the length of a batch. A name can only go stale by being deleted elsewhere,
   and gpxRemoveGuarded() re-tests the recording file under the mutex anyway. */
#define GPX_RM_BATCH 16
static char gpxRmNames[GPX_RM_BATCH][80]; /* web task only; keeps 1.3 kB off its 5 kB stack */
static uint16_t gpxRemoveAll(const char *dir, bool (*drop)(const char *name, const char *path)) {
  uint16_t n = 0;
  for (int pass = 0; pass < 200; pass++) { /* 200 x 16 = 3200 files, was a 1000 file cap */
    int found = 0;
    xSemaphoreTake(gpxCardMx, portMAX_DELAY);
    char mdir[64];
    snprintf(mdir, sizeof mdir, GPX_MNT "%s", dir);
    DIR *d = opendir(mdir); /* v1.0.59-M9N-35 CHANGE 1 — was SD.open() + openNextFile() (opened every file) */
    if (d) {
      struct dirent *e;
      while (found < GPX_RM_BATCH && (e = readdir(d)) != NULL) {
        if (e->d_type == DT_DIR) continue;
        char path[80];
        snprintf(path, sizeof path, "%s/%s", dir, e->d_name);
        if (drop(e->d_name, path)) snprintf(gpxRmNames[found++], sizeof gpxRmNames[0], "%s", path);
      }
      closedir(d);
    }
    xSemaphoreGive(gpxCardMx);
    if (!found) break;
    int done = 0;
    for (int i = 0; i < found; i++)
      if (gpxRemoveGuarded(gpxRmNames[i], NULL)) { n++; done++; }
    if (!done) break; /* nothing removable left: stop rather than rescan the same names */
    /* v1.1.11-M9N-35 CHANGE 2 — one tick to core 0 between batches. This runs on the web task,
       priority 1, core 0, where IDLE0 sits at priority 0 and only runs when nothing above it is
       schedulable. 200 passes x 16 files is up to 3,200 unlinks with no yield anywhere, which is
       the same shape as the v1.1.11 CHANGE 1 failure: a bounded-but-long stretch of core 0 with
       IDLE0 starved behind it. Matches the yield already used by the file-list and download
       handlers. Costs one tick per 16 files deleted. */
    vTaskDelay(1);
  }
  gpxCardReq = true;
  return n;
}
static bool gpxDropRide(const char *nm, const char *path) {
  size_t l = strlen(nm);
  return l > 4 && strcmp(nm + l - 4, ".gpx") == 0 && !(gpxFileOpen && strcmp(path, gpxPath) == 0); /* not the file being recorded */
}
static bool gpxDropRunCsv(const char *nm, const char *) {
  return strncmp(nm, "runs_", 5) == 0 && strlen(nm) > 9 && strcmp(nm + strlen(nm) - 4, ".csv") == 0;
}
static bool gpxDropTrace(const char *nm, const char *) {
  size_t l = strlen(nm);
  if (gpxTrId[0] && strncmp(nm, gpxTrId, strlen(gpxTrId)) == 0) return false; /* the run in progress */
  return l > 4 && strcmp(nm + l - 4, ".csv") == 0;
}
static void gpxHandleDeleteAll() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  if (!gpxPostOk()) return; /* v1.0.88-M9N-35 CHANGE 5 */
  if (!gpxSdMounted) { gpxWeb.send(404, "text/plain", "no card"); return; }
  uint16_t n = gpxRemoveAll(GPX_DIR, gpxDropRide);
  Serial.printf("[GPX] web: deleted all rides (%u files)\n", n);
  gpxWeb.send(200, "text/plain", String(n));
}
static void gpxHandleRunsClear() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  if (!gpxPostOk()) return; /* v1.0.88-M9N-35 CHANGE 5 */
  if (!gpxSdMounted) { gpxWeb.send(404, "text/plain", "no card"); return; }
  uint16_t n = gpxRemoveAll(GPX_DIR, gpxDropRunCsv) + gpxRemoveAll(GPX_RUNS_DIR, gpxDropTrace);
  Serial.printf("[GPX] web: run history deleted (%u files; best times kept)\n", n);
  gpxWeb.send(200, "text/plain", String(n));
}

static void gpxHandleDelete() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  if (!gpxPostOk()) return; /* v1.0.88-M9N-35 CHANGE 5 */
  String n = gpxWeb.arg("f");
  if (!gpxNameOk(n)) { gpxWeb.send(400, "text/plain", "bad name"); return; }
  char path[64];
  snprintf(path, sizeof path, GPX_DIR "/%s", n.c_str());
  bool busy = false; /* v1.0.73-M9N-35 BUG FIX 2 — the test moves inside the mutex, with the remove */
  bool ok = gpxRemoveGuarded(path, &busy);
  if (busy) { gpxWeb.send(409, "text/plain", "this file is being recorded"); return; }
  gpxCardReq = true; /* v1.0.57-M9N-35 CHANGE 2 — was gpxCardFreeAt = 0 */
  if (ok) Serial.printf("[GPX] web: deleted %s\n", path);
  gpxWeb.send(ok ? 200 : 404, "text/plain", ok ? "deleted" : "not deleted");
}

/* v1.0.66-M9N-35 CHANGE 2 — the /api/newfile route and its NEW FILE button are gone: v1.0.64 made LOGGING
   ON / OFF on the unit the only control, and the logger splits files by itself after a 15 min stop.
   gpxLoggerNewFile() and the writer's gpxNewFileReq block stay, unused, for a future serial command. */

static void gpxHandleLog() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  char b[720]; /* v1.1.15-M9N-35 CHANGE 2 — was 640. Worst case is gpxRestartLog (479) + the up/RAM
                  line (~45) + gpxLowNote (119) + '\n' = ~645: snprintf clipped the end, and the end
                  is gpxLowNote — the heap-low diagnostic — which only exists when a new low under
                  10,240 B was recorded. The web task's measured stack floor is 1,776 B, so +80 B
                  of stack is covered. */
  snprintf(b, sizeof b, "%s\nup %lu s, RAM free %lu B (lowest %lu B)\n%s%s", gpxRestartLog, (unsigned long)(millis() / 1000u),
           (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           gpxLowNote, gpxLowNote[0] ? "\n" : ""); /* v1.0.58-M9N-35 CHANGE 4 — where the lowest point happened */
  gpxWeb.send(200, "text/plain", b);
}

/* Firmware upload: multipart POST /update, written to the other app slot by the Update library.
   The new image runs PENDING_VERIFY; gpxLoggerLoop() confirms it after 15 s of running, a crash
   before that makes the bootloader go back to this one. */
static volatile bool gpxOtaStarted = false; /* v1.0.68-M9N-35 CHANGE 1 — the writer task can clear it too */
/* v1.0.88-M9N-35 CHANGE 4 — the Update library accepts any ESP32 app image. A tester who picks the master build
   (no logger) by mistake would install it, lose the hotspot and with it the web update path; the only way back is
   USB. The upload is now scanned, as it streams, for a string that only a logger build contains. Two are accepted:
   GPX_IMAGE_TAG, added here, and the "[GPX] SD mounted" line printed since the first logger build, so every earlier
   logger version can still be installed (a downgrade for a test). The master build has neither: gpx_logger.cpp is
   empty without ALTURA_GPX_LOGGER. The matcher is a plain byte-by-byte compare, which is correct because the first
   byte of each pattern occurs nowhere else in it, so a mismatch can only restart at index 0 or 1. The tag string is
   the scanner's own pattern, so it is referenced and survives --gc-sections; that is what puts it in every logger
   image from this version on. */
static const char gpxOtaPat0[] = "#altura-gpx-logger-image~";
static const char gpxOtaPat1[] = "[GPX] SD mounted: ";
static uint8_t gpxOtaK0 = 0, gpxOtaK1 = 0;
static bool gpxOtaTagged = false;
static void gpxOtaScan(const uint8_t *b, size_t n) {
  if (gpxOtaTagged) return;
  for (size_t i = 0; i < n; i++) {
    uint8_t c = b[i];
    if (c == (uint8_t)gpxOtaPat0[gpxOtaK0]) { if (!gpxOtaPat0[++gpxOtaK0]) { gpxOtaTagged = true; return; } }
    else gpxOtaK0 = (c == (uint8_t)gpxOtaPat0[0]) ? 1 : 0;
    if (c == (uint8_t)gpxOtaPat1[gpxOtaK1]) { if (!gpxOtaPat1[++gpxOtaK1]) { gpxOtaTagged = true; return; } }
    else gpxOtaK1 = (c == (uint8_t)gpxOtaPat1[0]) ? 1 : 0;
  }
}
static uint8_t gpxOtaRefused = 0; /* 0 no, 1 no page header (CHANGE 5), 2 not a logger image (CHANGE 4), 3 running image unconfirmed (v1.0.90 CHANGE 2), 4 no spare slot (v1.5.5 CHANGE 3), 5 no card, 6 card full, 7 not saved to the card (v1.6.0 CHANGE 1) */
/* v1.6.0-35-M9N CHANGE 1 — card update: the upload goes to GPX_UPD_NEW. gpxUpdCard says which path this upload
   took; gpxUpdOk drops on the first thing wrong (not an ESP32 image, too big for app0, a short card write). */
static bool gpxUpdCard = false, gpxUpdOk = false;
static File gpxUpdFile;
static sha256s_t gpxUpdSha;
static uint32_t gpxUpdLen = 0;
static void gpxUpdDiscard(void) { /* close and remove a part-saved upload */
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  if (gpxUpdFile) gpxUpdFile.close();
  if (gpxSdMounted) SD.remove(GPX_UPD_NEW);
  xSemaphoreGive(gpxCardMx);
}
/* v1.0.90-M9N-35 CHANGE 2 — from cyd-gps: while the running image is still PENDING_VERIFY (first 15 s after an
   update restart, see gpxOtaConfirmTick) the other slot holds the last known-good image. Writing a new upload into
   it then would leave nothing to roll back to. */
static bool gpxRunningImagePending(void) {
  const esp_partition_t *run = esp_ota_get_running_partition();
  esp_ota_img_states_t st;
  return run && esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY;
}
static void gpxHandleUpdateDone() {
  GPX_URI(); /* v1.0.58-M9N-35 CHANGE 4 */
  if (gpxOtaRefused) { /* v1.0.88-M9N-35 CHANGE 4 / 5 — decided in gpxHandleUpdateChunk(), nothing was written to flash */
    uint8_t why = gpxOtaRefused;
    gpxOtaRefused = 0;
    gpxOtaStarted = false;
    gpxOtaBusy = false;
    if (why == 1) gpxPostOk();
    else if (why == 3) gpxWeb.send(409, "text/plain", "the last update is not confirmed yet: wait 15 s and try again"); /* v1.0.90-M9N-35 CHANGE 2 */
    else if (why == 4) gpxWeb.send(409, "text/plain", "this unit has one firmware slot and cannot be updated over Wi-Fi: update it by USB. Nothing installed"); /* v1.5.5-35-M9N CHANGE 3 */
    else if (why == 5) gpxWeb.send(409, "text/plain", "no card: this unit needs its card to update. Nothing installed");                  /* v1.6.0-35-M9N CHANGE 1 */
    else if (why == 6) gpxWeb.send(409, "text/plain", "the card is full: delete some rides and try again. Nothing installed");          /* v1.6.0-35-M9N CHANGE 1 */
    else if (why == 7) gpxWeb.send(500, "text/plain", "the file could not be saved to the card, or is not a firmware file. Nothing installed"); /* v1.6.0-35-M9N CHANGE 1 */
    else gpxWeb.send(400, "text/plain", "not an Altura GPX logger image (the master build has no logger): nothing installed");
    return;
  }
  if (gpxOtaStarted && gpxUpdCard) { /* v1.6.0-35-M9N CHANGE 1 — saved to the card: hand over to the updater */
    char hex[65]; uint8_t dg[32];
    sha256s_finish(&gpxUpdSha, dg);
    for (int i = 0; i < 32; i++) sprintf(hex + 2 * i, "%02x", dg[i]);
    hex[64] = 0;
    Preferences p;
    bool nv = p.begin(GPX_UPD_NS, false);
    if (nv) {
      p.putUInt("len", gpxUpdLen); p.putString("sha", hex); p.putUInt("stage", 0); p.putUInt("tries", 0);
      p.putUInt("res", 0); p.putUInt("tabort", 0); p.putUInt("req", 1); p.end();
    }
    esp_err_t e = (nv && gpxUpdPart) ? esp_ota_set_boot_partition(gpxUpdPart) : ESP_FAIL;
    gpxOtaStarted = false;
    if (e != ESP_OK) {
      if (nv && p.begin(GPX_UPD_NS, false)) { p.putUInt("req", 0); p.end(); }
      gpxUpdDiscard();
      gpxOtaBusy = false;
      Serial.printf("[GPX] card update: hand-over failed (%s)\n", esp_err_to_name(e));
      gpxWeb.send(500, "text/plain", "could not start the updater. Nothing installed");
      return;
    }
    gpxWeb.send(200, "text/plain", "saved, installing");
    Serial.printf("[GPX] firmware %lu bytes saved to the card, restarting into the updater\n", (unsigned long)gpxUpdLen);
    Serial.flush();
    vTaskDelay(pdMS_TO_TICKS(800));
    ESP.restart();
  }
  bool ok = gpxOtaStarted && !Update.hasError() && Update.isFinished();
  if (ok) {
    gpxWeb.send(200, "text/plain", "installed, restarting");
    Serial.println("[GPX] firmware installed, restarting");
    Serial.flush();
    vTaskDelay(pdMS_TO_TICKS(800));
    ESP.restart();
  } else {
    String e = gpxOtaStarted ? String(Update.errorString()) : String("no file");
    Serial.printf("[GPX] firmware upload failed: %s\n", e.c_str());
    gpxOtaBusy = false; /* v1.0.61-M9N-35 CHANGE 1 — logging and timer resume */
    gpxWeb.send(500, "text/plain", e);
  }
  gpxOtaStarted = false;
}
static void gpxHandleUpdateChunk() {
  HTTPUpload &up = gpxWeb.upload();
  gpxOtaAt = millis(); /* v1.0.68-M9N-35 CHANGE 1 — every event is progress */
  if (up.status == UPLOAD_FILE_START) {
    Serial.printf("[GPX] firmware upload: %s\n", up.filename.c_str());
    gpxOtaRefused = 0;
    gpxOtaTagged = false; gpxOtaK0 = gpxOtaK1 = 0; /* v1.0.88-M9N-35 CHANGE 4 */
    if (!gpxWeb.header(GPX_POST_HDR).length()) { /* v1.0.88-M9N-35 CHANGE 5 — the body still streams in, but nothing is written */
      gpxOtaRefused = 1;
      Serial.println("[GPX] firmware upload refused: no " GPX_POST_HDR " header");
      return;
    }
    gpxUpdCard = false; /* v1.6.0-35-M9N CHANGE 1 */
    if (gpxOtaModeV == GPX_OTA_NONE) { /* v1.5.5-35-M9N CHANGE 3 — before Update.begin(), which would pick the running slot; v1.6.0-35-M9N CHANGE 1 — was !gpxOtaAvail() */
      gpxOtaRefused = 4;
      Serial.println("[GPX] firmware upload refused: no spare app slot on this unit (USB update only)");
      return;
    }
    if (gpxRunningImagePending()) { /* v1.0.90-M9N-35 CHANGE 2 */
      gpxOtaRefused = 3;
      Serial.println("[GPX] firmware upload refused: the running image is not confirmed yet");
      return;
    }
    if (gpxOtaModeV == GPX_OTA_CARD) { /* v1.6.0-35-M9N CHANGE 1 */
      if (!gpxSdMounted) { gpxOtaRefused = 5; Serial.println("[GPX] firmware upload refused: no card"); return; }
      if (gpxCardFreeMb < GPX_UPD_MIN_FREE_MB) { gpxOtaRefused = 6; Serial.println("[GPX] firmware upload refused: card full"); return; }
    }
    gpxOtaBusy = true; /* v1.0.61-M9N-35 CHANGE 1 — logging and timer paused */
    vTaskDelay(pdMS_TO_TICKS(300)); /* lets the writer finish a flush already under way */
    if (gpxOtaModeV == GPX_OTA_CARD) { /* v1.6.0-35-M9N CHANGE 1 — to the card, not to a second slot */
      gpxUpdCard = true; gpxUpdOk = true; gpxUpdLen = 0; sha256s_init(&gpxUpdSha);
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      SD.mkdir(GPX_UPD_DIR);
      SD.remove(GPX_UPD_NEW);
      gpxUpdFile = SD.open(GPX_UPD_NEW, FILE_WRITE);
      xSemaphoreGive(gpxCardMx);
      gpxOtaStarted = (bool)gpxUpdFile;
      if (!gpxOtaStarted) { Serial.println("[GPX] card update: " GPX_UPD_NEW " could not be opened"); gpxOtaRefused = 7; gpxOtaBusy = false; }
      return;
    }
    gpxOtaStarted = Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH);
    if (!gpxOtaStarted) { Serial.printf("[GPX] Update.begin: %s\n", Update.errorString()); gpxOtaBusy = false; }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (gpxOtaStarted) gpxOtaScan(up.buf, up.currentSize); /* v1.0.88-M9N-35 CHANGE 4 */
    if (gpxOtaStarted && gpxUpdCard) { /* v1.6.0-35-M9N CHANGE 1 */
      if (gpxUpdLen == 0 && up.currentSize && up.buf[0] != 0xE9) gpxUpdOk = false; /* not an ESP32 app image */
      if (gpxUpdPart == NULL || gpxUpdLen + up.currentSize > 0x300000u) gpxUpdOk = false; /* larger than app0 */
      if (gpxUpdOk) {
        xSemaphoreTake(gpxCardMx, portMAX_DELAY);
        if (gpxUpdFile.write(up.buf, up.currentSize) != up.currentSize) gpxUpdOk = false;
        xSemaphoreGive(gpxCardMx);
        sha256s_update(&gpxUpdSha, up.buf, up.currentSize);
        gpxUpdLen += up.currentSize;
      }
      return;
    }
    if (gpxOtaStarted && Update.write(up.buf, up.currentSize) != up.currentSize) Serial.printf("[GPX] Update.write: %s\n", Update.errorString());
  } else if (up.status == UPLOAD_FILE_END) {
    if (gpxOtaStarted && gpxUpdCard) { /* v1.6.0-35-M9N CHANGE 1 */
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      gpxUpdFile.close();
      xSemaphoreGive(gpxCardMx);
      if (!gpxOtaTagged) { gpxOtaRefused = 2; Serial.println("[GPX] firmware upload refused: not an Altura GPX logger image"); }
      else if (!gpxUpdOk || gpxUpdLen == 0) { gpxOtaRefused = 7; Serial.println("[GPX] firmware upload refused: not saved to the card"); }
      if (gpxOtaRefused) gpxUpdDiscard();
      return;
    }
    /* v1.0.88-M9N-35 CHANGE 4 — decided here, before Update.end(): end() is what points the bootloader at the new
       slot, and Update.abort() after it would not point it back. */
    if (gpxOtaStarted && !gpxOtaTagged) { Update.abort(); gpxOtaRefused = 2; Serial.println("[GPX] firmware upload refused: not an Altura GPX logger image"); }
    else if (gpxOtaStarted && Update.end(true)) Serial.printf("[GPX] firmware %u bytes written\n", (unsigned)up.totalSize);
    else if (gpxOtaStarted) Serial.printf("[GPX] Update.end: %s\n", Update.errorString());
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    if (gpxOtaStarted && gpxUpdCard) gpxUpdDiscard(); /* v1.6.0-35-M9N CHANGE 1 */
    else if (gpxOtaStarted) Update.abort();
    gpxOtaStarted = false;
    gpxOtaBusy = false; /* v1.0.61-M9N-35 CHANGE 1 */
  }
}

static void gpxWebRoutes() {
  gpxWeb.on("/", HTTP_GET, gpxHandleIndex);
  gpxWeb.on("/api/status", HTTP_GET, gpxHandleStatus);
  gpxWeb.on("/api/files", HTTP_GET, gpxHandleFiles);
  gpxWeb.on("/dl", HTTP_GET, gpxHandleDownload);
  gpxWeb.on("/api/del", HTTP_POST, gpxHandleDelete);
  gpxWeb.on("/api/delall", HTTP_POST, gpxHandleDeleteAll);   /* v1.0.57-M9N-35 CHANGE 3 */
  gpxWeb.on("/api/runsclear", HTTP_POST, gpxHandleRunsClear); /* v1.0.57-M9N-35 CHANGE 3 */
  gpxWeb.on("/api/log", HTTP_GET, gpxHandleLog);
  gpxWeb.on("/update", HTTP_POST, gpxHandleUpdateDone, gpxHandleUpdateChunk);
  gpxWeb.onNotFound([]() { gpxWeb.send(404, "text/plain", "not found"); });
}

/* The core marks a new image valid at boot unless this returns true (CONFIG_APP_ROLLBACK_ENABLE). */
extern "C" bool verifyRollbackLater() { return true; }

static bool gpxHotspotWanted = false; /* v1.0.90-M9N-35 CHANGE 3 — gpxHotspotSet(true) was called this boot */
static void gpxOtaConfirmTick() {
  if (gpxOtaConfirmed || millis() < 15000u) return;
  /* v1.0.90-M9N-35 CHANGE 3 — from cyd-gps: a new image is only confirmed once the way to replace it works. If the
     hotspot was asked for (saved WI-FI setting) the AP and the web server must be up; a build whose hotspot is
     broken then stays unconfirmed and the next reset rolls back to the previous one instead of leaving a unit that
     can only be updated over USB. Without the hotspot setting, 15 s of running is the test, as before. */
  if (gpxHotspotWanted && !(gpxApUp && gpxWebStarted)) return;
  gpxOtaConfirmed = true;
  const esp_partition_t *run = esp_ota_get_running_partition();
  esp_ota_img_states_t st;
  if (run && esp_ota_get_state_partition(run, &st) == ESP_OK && st == ESP_OTA_IMG_PENDING_VERIFY) {
    esp_err_t e = esp_ota_mark_app_valid_cancel_rollback();
    Serial.printf("[GPX] new firmware in %s confirmed after 15 s (%s)\n", run->label, esp_err_to_name(e));
  }
  if (gpxOtaModeV == GPX_OTA_CARD) { /* v1.6.0-35-M9N CHANGE 1 — close the card update off: this firmware is the one that stays */
    Preferences p;
    if (p.begin(GPX_UPD_NS, false)) {
      uint32_t res = p.getUInt("res", 0);
      if (p.getUInt("stage", 0) == 2 && res == 1) { res = 10; p.putUInt("res", res); } /* written, and now confirmed */
      if (p.getUInt("stage", 0) != 0) p.putUInt("stage", 0);
      if (p.getUInt("req", 0) != 0) p.putUInt("req", 0);
      p.end();
      gpxUpdRes = (uint8_t)res;
    }
    if (gpxSdMounted && gpxCardMx) {
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      if (SD.exists(GPX_UPD_NEW)) SD.remove(GPX_UPD_NEW);
      xSemaphoreGive(gpxCardMx);
    }
  }
}

/* v1.0.95-M9N-35 CHANGE 1 — off on ESP32 core 4.0.0. Its WiFiGeneric refuses to initialise when the
   driver was already brought up by a raw esp_wifi_init(): "E wifi_init: Failed to init, WiFi is
   initialized by esp_wifi_init". WiFi.mode(WIFI_AP) and WiFi.softAP() then both fail, gpxApUp stays
   false, and gpxHotspotSet() takes its !gpxApUp branch into gpxRestartHotspotOff() — so the unit
   restarts every time the hotspot is switched on. Core 3.3.13 tolerated the pre-init. Measured on the
   bench 2026-12-04: 95,696 B free at the GPX_WIFI_MIN_FREE check, so this was never a RAM shortage.
   With the switch off the core's own defaults apply (static RX 4, dynamic RX 32, dynamic TX 32,
   AMPDU on). Define it again to restore the v1.0.53-M9N-35 CHANGE 2 tuning on a core that allows it. */
//#define GPX_WIFI_PREINIT

#ifdef GPX_WIFI_PREINIT
/* v1.0.53-M9N-35 CHANGE 2 — init the Wi-Fi driver with small buffer counts before WiFi.mode() does it with the
   core's defaults (static RX 4, dynamic RX 32, dynamic TX 32, AMPDU on). Same static/cache values as the core. */
static void gpxWifiPreInit(void) {
  Network.begin(); /* netif + event loop, as the core does before esp_wifi_init() */
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  cfg.static_rx_buf_num = 4;
  cfg.dynamic_rx_buf_num = GPX_WIFI_DYN_RX;
  cfg.static_tx_buf_num = 0;
  cfg.tx_buf_type = 1;
  cfg.dynamic_tx_buf_num = GPX_WIFI_DYN_TX;
  cfg.cache_tx_buf_num = 4;
  cfg.ampdu_rx_enable = 0;
  cfg.ampdu_tx_enable = 0;
  cfg.amsdu_tx_enable = 0;
  esp_err_t e = esp_wifi_init(&cfg);
  Serial.printf("[GPX] wifi pre-init %s (dyn rx %d tx %d, ampdu off)\n", e == ESP_OK ? "ok" : esp_err_to_name(e), GPX_WIFI_DYN_RX, GPX_WIFI_DYN_TX);
}
#endif /* GPX_WIFI_PREINIT — v1.0.95-M9N-35 CHANGE 1 */

/* v1.0.53-M9N-35 CHANGE 2 — bench trace (Serial only): heap when a phone joins or leaves the hotspot. */
static void gpxWifiEvent(arduino_event_id_t id) {
  if (id == ARDUINO_EVENT_WIFI_AP_STACONNECTED) gpxHeap("phone joined");
  else if (id == ARDUINO_EVENT_WIFI_AP_STADISCONNECTED) gpxHeap("phone left");
}

/* v1.0.50-M9N-35 CHANGE 2 — hotspot off = setting saved off + clean restart. Writes pending points first. */
static void gpxRestartHotspotOff(void) {
  /* v1.0.92-M9N-35 CHANGE 5 — gpxWifiSettingSave(false) removed with NVS "wifi_on" */
  Serial.println("[GPX] hotspot off: restarting");
  /* v1.1.22-M9N-35 CHANGE 1 — first, so it covers the card flush below as well as the boot that
     follows. Without it the GPX LOG screen stays frozen on the glass until the splash is drawn. */
  gpxRestartShield();
  if (gpxSdMounted && gpxCardMx) {
    gpxLoggerNewFile();                 /* the writer writes the last points and closes the file */
    for (int i = 0; i < 20 && gpxNewFileReq; i++) vTaskDelay(pdMS_TO_TICKS(50));
    xSemaphoreTake(gpxCardMx, pdMS_TO_TICKS(1000)); /* no restart in the middle of a card write */
  }
  Serial.flush();
  ESP.restart();
}

void gpxHotspotSet(bool on) {
  if (on) gpxHotspotWanted = true; /* v1.0.90-M9N-35 CHANGE 3 */
  if (on == gpxApUp) return;
  if (on) {
    gpxBleOff(); /* v1.0.46-M9N-35 CHANGE 2 — BLE and the hotspot do not fit together */
    gpxHeap("ble off");
    gpxDrawBufSmall(); /* v1.0.54-M9N-35 CHANGE 1 — 30,720 -> 15,360 B draw buffer while the hotspot is up */
    gpxHeap("draw buffer");
    uint8_t mac[6];
    esp_read_mac(mac, ESP_MAC_WIFI_SOFTAP); /* v1.0.47-M9N-35 CHANGE 1 — was WiFi.macAddress() (zeros before init) */
    snprintf(gpxSsid, sizeof gpxSsid, "ALTURA-%02X%02X", mac[4], mac[5]);
    /* v1.0.44-M9N-35 CHANGE 1 — the Wi-Fi driver abort()s (boot loop) when its allocations fail, so start the
       hotspot only with GPX_WIFI_MIN_FREE internal bytes free; otherwise say so and restart with it off. */
    uint32_t freeNow = heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (freeNow < GPX_WIFI_MIN_FREE) {
      Serial.printf("[GPX] hotspot NOT started: %lu bytes free, need %lu; restarting with it off\n", (unsigned long)freeNow, (unsigned long)GPX_WIFI_MIN_FREE);
      gpxRestartHotspotOff(); /* v1.0.50-M9N-35 CHANGE 2 — BLE is down already: a clean boot brings it back */
    }
#ifdef GPX_WIFI_PREINIT
    gpxWifiPreInit(); /* v1.0.53-M9N-35 CHANGE 2; v1.0.95-M9N-35 CHANGE 1 — switch at the definition */
#else
    Network.begin(); /* v1.0.95-M9N-35 CHANGE 1 — gpxWifiPreInit() did this before esp_wifi_init(); the
                        netif and event loop still have to be up before WiFi.mode(). Idempotent. */
#endif
    WiFi.onEvent(gpxWifiEvent);
    WiFi.mode(WIFI_AP); /* AP only — no STA, no TLS (PLAN.md decisions 2026-11-27) */
    gpxHeap("wifi driver"); /* v1.0.47-M9N-35 CHANGE 1 — driver vs AP split of the 55 KB */
    gpxApUp = WiFi.softAP(gpxSsid, gpxPass, 1, 0, 2); /* v1.0.57-M9N-35 CHANGE 5 — was GPX_AP_PASS */ /* v1.0.47-M9N-35 CHANGE 1 — channel 1, max 2 stations (was 4) */
    Serial.printf("[GPX] hotspot %s / %s %s at http://%s\n", gpxSsid, gpxPass, gpxApUp ? "up" : "FAILED", WiFi.softAPIP().toString().c_str());
    gpxHeap("ap");
    if (!gpxApUp) gpxRestartHotspotOff(); /* v1.0.50-M9N-35 CHANGE 2 */
    if (!gpxWebStarted) {
      gpxWebRoutes(); /* v1.0.50-M9N-35 CHANGE 1 — was "/" = JSON status only */
      static const char *keep[] = { GPX_POST_HDR }; /* collectHeaders() takes const char *[] */
      gpxWeb.collectHeaders(keep, 1); /* v1.0.88-M9N-35 CHANGE 5 — WebServer drops headers it is not told to keep */
      gpxWeb.begin();
      xTaskCreatePinnedToCore(gpxWebTask, "GPXWEB", GPX_WEB_TASK_STACK, NULL, GPX_WEB_TASK_PRIO, &gpxWebTaskH, GPX_WEB_TASK_CORE); /* v1.0.54-M9N-35 CHANGE 2 — handle kept */
      gpxWebStarted = true;
    } else {
      gpxWeb.begin(); /* v1.0.49-M9N-35 CHANGE 2 — listening socket again after a hotspot off/on */
    }
    gpxHeap("web");
  } else {
    gpxRestartHotspotOff(); /* v1.0.50-M9N-35 CHANGE 2 — was: AP down, Wi-Fi off, BLE back (left ~24 KB less free) */
  }
}

bool gpxHotspotOn(void) { return gpxApUp; }
const char *gpxApPass(void) { return gpxPass; } /* v1.0.57-M9N-35 CHANGE 5 — was GPX_AP_PASS; v1.0.49-M9N-35 CHANGE 2 */

/* ---- phase 2: logger (v1.0.48-M9N-35 CHANGE 1) ---- */
void gpxLoggerFix(int32_t lat_e7, int32_t lon_e7, float alt_m, float spd_kmh, float hdg_deg, float hdgacc_deg, uint8_t sats, float hdop,
                  uint8_t fix_type, float vdop, float pdop, /* v1.6.0-35-M9N GPX1.1-STD — NAV-PVT fixType and NAV-DOP vDOP/pDOP for GPX <fix>/<vdop>/<pdop> */
                  float sacc_kmh, uint16_t year, uint8_t mon, uint8_t day, uint8_t hh, uint8_t mm, uint8_t ss, int32_t nano,
                  double trip_km, double total_km, uint32_t now_ms) {
  /* v1.5.4-35-M9N BUG FIX 3 — consumed here, on gpsTask, before gpx_decide() below. Always taken,
     even when the early returns follow, so a reset made while logging was off cannot mark a later
     session; applied only when there is a session to mark. */
  if (gpxTripMarkReq) {
    gpxTripMarkReq = false;
    if (gpxLogOn) gpx_decide_mark_trip(&gpxDec);
  }
  /* v1.5.5-35-M9N CHANGE 1 — this epoch's stage-mark requests, taken before anything can return so
     none is left standing for a later epoch it does not belong to. */
  const uint8_t mkGate = gpxGateReq; gpxGateReq = 0;
  const bool mkSwStart = gpxSwStartReq; if (mkSwStart) gpxSwStartReq = false;
  const bool mkSwPause = gpxSwPauseReq; const uint32_t mkSwPauseMs = gpxSwPauseMs; if (mkSwPause) gpxSwPauseReq = false;
  const bool mkNewFile = gpxMarksNewFileReq; if (mkNewFile) gpxMarksNewFileReq = false;
  if (!gpxLogOn || gpxState == GPX_ST_NOCARD || gpxState == GPX_ST_ERR || gpxState == GPX_ST_FULL || gpxOtaBusy || year < 2020) {
    gpx_marks_reset(&gpxMarks); /* v1.5.5-35-M9N CHANGE 1 — nothing is being logged: no mark waits for a later session */
  }
  if (!gpxLogOn) return; /* v1.0.64-M9N-35 CHANGE 2 */
  if (gpxState == GPX_ST_NOCARD || gpxState == GPX_ST_ERR || gpxState == GPX_ST_FULL) return; /* v1.0.88-M9N-35 CHANGE 3 — FULL */
  if (gpxOtaBusy) return; /* v1.0.61-M9N-35 CHANGE 1 */
  if (year < 2020) { gpxNoTime++; return; } /* no usable UTC yet: a point without a time is useless in a GPX */
  { /* v1.5.5-35-M9N CHANGE 1 — stamp the requests with this fix's own UTC. The pause is applied
       before the new-file drop, so a pause and a reset that reach the same epoch leave nothing. */
    gpx_utc_t mkT;
    gpx_utc_from_pvt(&mkT, year, mon, day, hh, mm, ss, nano);
    if (mkGate) gpx_marks_gate(&gpxMarks, mkGate == 2, now_ms, &mkT);
    if (mkSwStart) gpx_marks_sw_start(&gpxMarks, &mkT);
    if (mkSwPause) gpx_marks_sw_pause(&gpxMarks, mkSwPauseMs);
    if (mkNewFile) gpx_marks_newfile(&gpxMarks);
  }
  /* v1.0.64-M9N-35 CHANGE 1 — the decider needs the receiver's speed accuracy to tell a standstill under
     trees (a few km/h with a large sAcc) from a real crawl. */
  uint8_t f = gpx_decide(&gpxDec, lat_e7, lon_e7, now_ms, spd_kmh, sacc_kmh, hdop, sats);
  gpx_point_t p;
  p.lat_e7 = lat_e7; p.lon_e7 = lon_e7; p.alt_m = alt_m; p.spd_kmh = spd_kmh; p.hdg_deg = hdg_deg; p.hdgacc_deg = hdgacc_deg; /* v1.1.14-M9N-35 CHANGE 2 */ p.hdop = hdop; p.sats = sats;
  p.fix_type = fix_type; p.vdop = vdop; p.pdop = pdop; /* v1.6.0-35-M9N GPX1.1-STD — standard GPX <fix>/<vdop>/<pdop> */
  p.trip_km = trip_km; p.total_km = total_km;
  p.mk = GPX_MK_NONE; p.mk_ms = 0; memset(&p.mk_t, 0, sizeof p.mk_t); /* v1.5.5-35-M9N CHANGE 1 — p is built field by field: without this the mark is whatever the stack held */
  /* v1.1.2-M9N-35 CHANGE 1 — GAP is last: STOP and TRIP0 say more about the point itself, and only
     one <type> can be written. A trip reset happens at a control, where the car is stationary. */
  p.kind = (f & GPX_F_STOP) ? GPX_KIND_STOP : (f & GPX_F_TRIP0) ? GPX_KIND_TRIP0
         : (f & GPX_F_GAP) ? GPX_KIND_GAP : GPX_KIND_NONE;
  gpx_utc_from_pvt(&p.t, year, mon, day, hh, mm, ss, nano);
  if (!(f & GPX_F_WRITE)) { /* v1.0.64-M9N-35 CHANGE 3 — stopped: keep the fix for the launch, write nothing */
    if ((f & GPX_F_QOK) && !gpxDec.moving && now_ms - gpxLaunchLastMs >= GPX_LAUNCH_MS) { /* v1.0.67-M9N-35 CHANGE 1 — was GPX_MIN_DT_MS (200 ms) */
      gpxLaunchLastMs = now_ms;
      gpxLaunch[gpxLaunchHead] = p;
      gpxLaunchHead = (uint8_t)((gpxLaunchHead + 1) % GPX_LAUNCH_N);
      if (gpxLaunchN < GPX_LAUNCH_N) gpxLaunchN++;
    }
    return;
  }
  /* v1.5.5-35-M9N CHANGE 1 — the stage mark this point carries, if one is waiting. The launch-ring
     copies above were taken with mk NONE, so only the current point ever has one. It is popped
     below, and only once the point is in the pending buffer: a point dropped for a full buffer
     leaves its mark for the next one. */
  uint8_t mk = gpx_marks_peek(&gpxMarks, &p, now_ms);
  char line[GPX_POINT_MAX];
  int n = gpx_fmt_point(line, sizeof line, &p);
  if (mk != GPX_MK_NONE && (n <= 0 || n >= (int)sizeof line)) {
    /* A mark must never cost a track point. tests/test_gpx.c pins the worst case at 483 B, so this
       cannot happen; if it ever did, leaving the mark pending would drop every point after it too. */
    gpx_marks_pop(&gpxMarks, mk);
    mk = GPX_MK_NONE; p.mk = GPX_MK_NONE;
    n = gpx_fmt_point(line, sizeof line, &p);
  }
  if (n <= 0 || n >= (int)sizeof line) return;
  xSemaphoreTake(gpxPendMx, portMAX_DELAY);
  if (!gpxStemSet) { gpx_fmt_stem(gpxStem, sizeof gpxStem, &p.t); gpxStemSet = true; }
  if (f & GPX_F_NEWFILE) { /* v1.0.64-M9N-35 CHANGE 4 — long stop: the writer closes this file here and opens the next */
    char stem[20];
    gpx_fmt_stem(stem, sizeof stem, &p.t);
    if (gpx_pending_mark_split(&gpxPend, stem)) gpxFirstPointInFile = true;
  }
  bool segbreak = (f & GPX_F_NEWSEG) && !gpxFirstPointInFile;
  size_t need = (size_t)n + (segbreak ? sizeof(GPX_SEGBREAK) - 1 : 0);
  if (gpxPend.len + need <= gpxPend.cap) {
    if (segbreak) gpx_pending_add(&gpxPend, GPX_SEGBREAK, sizeof(GPX_SEGBREAK) - 1);
    if (f & GPX_F_START) { /* the stationary fix and the confirmation window, oldest first */
      uint8_t idx = (uint8_t)((gpxLaunchHead + GPX_LAUNCH_N - gpxLaunchN) % GPX_LAUNCH_N);
      for (uint8_t i = 0; i < gpxLaunchN; i++) {
        char lb[GPX_POINT_MAX];
        int ln = gpx_fmt_point(lb, sizeof lb, &gpxLaunch[idx]);
        idx = (uint8_t)((idx + 1) % GPX_LAUNCH_N);
        if (ln <= 0 || ln >= (int)sizeof lb) continue;
        if (gpxPend.len + (size_t)ln + (size_t)n > gpxPend.cap) break; /* keep room for the current point */
        gpx_pending_add(&gpxPend, lb, (size_t)ln);
        gpxPend.points++;
      }
    }
    gpx_pending_add(&gpxPend, line, (size_t)n);
    gpxPend.points++;
    gpxFirstPointInFile = false;
    if (mk != GPX_MK_NONE) gpx_marks_pop(&gpxMarks, mk); /* v1.5.5-35-M9N CHANGE 1 — written: consume it */
  } else {
    gpxDrops++; /* v1.0.49-M9N-35 — one global count; the per-buffer one swaps with the buffers */
    mk = GPX_MK_NONE; /* v1.5.5-35-M9N CHANGE 1 — not written: the mark stays pending */
  }
  gpxLaunchN = 0; gpxLaunchHead = 0; /* v1.0.64 — the ring is only for the next launch */
  xSemaphoreGive(gpxPendMx);
#ifdef ALTURA_SIM
  /* v1.5.5-35-M9N CHANGE 1 — bench trace, simulator build only: one line per mark written, so a
     bench run shows the three kinds reaching the file without pulling the card. Outside the mutex. */
  if (mk != GPX_MK_NONE) Serial.printf("[GPX] mark %s written\n", mk == GPX_MK_GO ? "go" : mk == GPX_MK_SW0 ? "sw0" : "sw1");
#endif
}

void gpxLoggerNewFile(void) { gpxMarksNewFileReq = true; /* v1.5.5-35-M9N CHANGE 1 */ gpxNewFileReq = true; }

/* v1.5.5-35-M9N CHANGE 1 — stage marks; gpx_marks.h says what each is for. All three only raise a
   request, which gpxLoggerFix() consumes: none of them touches gpxMarks or blocks, so the gate and
   the stopwatch latch may call them from inside the sketch's critical section. */
void gpxLoggerGate(bool moving) { gpxGateReq = moving ? 2 : 1; }
void gpxLoggerSwStart(void) { gpxSwStartReq = true; }
void gpxLoggerSwPause(uint32_t elapsed_ms) { gpxSwPauseMs = elapsed_ms; gpxSwPauseReq = true; }

/* v1.0.64-M9N-35 CHANGE 6 — the co-driver zeroed TRIP (stage start / TC): break the track there and mark the
   first point of the new segment, so the page can show where each stage began. */
void gpxLoggerTripMark(void) { gpxTripMarkReq = true; } /* v1.5.4-35-M9N BUG FIX 3 — was a direct gpx_decide_mark_trip() from the UI task */

/* ---- phase 3: acceleration timer (v1.0.49-M9N-35 CHANGE 1) ----
   gpsTask (core 0) feeds every epoch; the UI (core 1) copies a view under gpxAccMux. A finished run
   is handed to the writer task, which appends it to runs_mph.csv / runs_kmh.csv and saves improved
   best times in NVS namespace "acc" (keys m0..m5 mph set, k0..k5 km/h set). */
static void gpxAccLoadBest(void) {
  Preferences p;
  bool ok = p.begin("acc", false);
  for (int s = 0; s < 2; s++)
    for (int i = 0; i < ACC_MAX_TARGETS; i++) {
      char k[4] = { s ? 'k' : 'm', (char)('0' + i), 0, 0 };
      gpxAccBest[s][i] = ok ? p.getFloat(k, -1.0f) : -1.0f;
    }
  if (ok) p.end();
}

static void gpxAccSaveBest(void) {
  float b[2][ACC_MAX_TARGETS];
  portENTER_CRITICAL(&gpxAccMux);
  memcpy(b, gpxAccBest, sizeof b);
  portEXIT_CRITICAL(&gpxAccMux);
  Preferences p;
  if (!p.begin("acc", false)) return;
  for (int s = 0; s < 2; s++)
    for (int i = 0; i < ACC_MAX_TARGETS; i++) {
      char k[4] = { s ? 'k' : 'm', (char)('0' + i), 0, 0 };
      p.putFloat(k, b[s][i]);
    }
  p.end();
}

void gpxAccelSetUnit(bool kmh) { gpxAccUnitReq = kmh ? 1 : 0; gpxUnitKmh = kmh; }
void gpxAccelClearBest(void) { gpxAccClearReq = true; }

void gpxAccelFeed(uint32_t itow, float kmh, bool ok, float rate_hz, float alt_m, bool alt_ok,
                  uint16_t year, uint8_t mon, uint8_t day, uint8_t hh, uint8_t mm, uint8_t ss, int32_t nano) {
  if (!gpxAccReady) return;
  if (gpxOtaBusy) return; /* v1.0.61-M9N-35 CHANGE 1 — a run in progress ends interrupted (sample gap) after the upload */
  if (gpxAccUnitReq >= 0) {
    portENTER_CRITICAL(&gpxAccMux);
    acc_set_targets(&gpxAcc, gpxAccUnitReq ? &ACC_SET_KMH : &ACC_SET_MPH);
    gpxAccHasLast = false;
    portEXIT_CRITICAL(&gpxAccMux);
    gpxAccUnitReq = -1;
  }
  if (gpxAccClearReq) {
    portENTER_CRITICAL(&gpxAccMux);
    for (int s = 0; s < 2; s++) for (int i = 0; i < ACC_MAX_TARGETS; i++) gpxAccBest[s][i] = -1.0f;
    portEXIT_CRITICAL(&gpxAccMux);
    gpxAccClearReq = false;
    gpxAccBestDirty = true;
  }
  acc_set_alt(&gpxAcc, alt_m, alt_ok);
  bool improved = false;
  /* v1.0.57-M9N-35 CHANGE 6 — name of the trace if a run starts on this epoch (UTC of the start) */
  char trId[24] = "";
  if (gpxAcc.phase == ACC_ARMED) {
    if (year >= 2020) { gpx_utc_t u; gpx_utc_from_pvt(&u, year, mon, day, hh, mm, ss, nano); gpx_fmt_stem(trId, sizeof trId, &u); }
    else snprintf(trId, sizeof trId, "t%lu", (unsigned long)itow);
  }
  portENTER_CRITICAL(&gpxAccMux);
  acc_phase_t phase0 = gpxAcc.phase;
  bool done = acc_step(&gpxAcc, itow, kmh, ok, rate_hz);
  if (phase0 != ACC_RUNNING && gpxAcc.phase == ACC_RUNNING && trId[0]) { /* a run started: new trace, the rest sample before it first */
    memcpy(gpxTrId, trId, sizeof gpxTrId);
    gpxTrFresh = true; gpxTrN = 0; gpxTrCount = 0;
    gpxTrP1 = gpxAcc.p1_ms;
    gpxTr[gpxTrN].ms = (int32_t)(gpxTrLastItow - gpxTrP1); gpxTr[gpxTrN].kmh = gpxTrLastKmh; gpxTrN++;
  }
  if (gpxTrId[0] && (gpxAcc.phase == ACC_RUNNING || done)) {
    int32_t rel = (int32_t)(itow - gpxTrP1);
    if (gpxTrN < GPX_TR_N) { gpxTr[gpxTrN].ms = rel; gpxTr[gpxTrN].kmh = kmh; gpxTrN++; } else gpxTrDrops++;
    if (gpxTrCount == 0) gpxTrFirst = rel;
    gpxTrLast = rel; gpxTrCount++;
  }
  gpxTrLastItow = itow; gpxTrLastKmh = kmh;
  gpxAccSpeed = kmh; gpxAccOk = ok; gpxAccItow = itow;
  if (done) { /* v1.0.58-M9N-35 CHANGE 3 — a run that reached no target (GPS speed noise while parked) is not a run */
    bool reached = false;
    for (uint8_t i = 0; i < gpxAcc.set->n; i++) if (gpxAcc.res.t_s[i] >= 0.0f) reached = true;
    if (!reached) { gpxAccDiscarded = true; gpxTrDiscard = true; }
  }
  if (done && !gpxAccDiscarded) {
    gpxAccLast = gpxAcc.res;
    gpxAccHasLast = true;
    gpxAccRuns++;
    { /* v1.0.91-M9N-35 CHANGE 3 */
      gpx_acc_run_t &q = gpxRecent[gpxRecentHead];
      q.mph = gpxAcc.set->mph; q.aborted = gpxAcc.res.aborted; q.low_rate = gpxAcc.res.low_rate;
      q.has_time = year >= 2020; q.hh = hh; q.mm = mm; q.ss = ss;
      for (uint8_t i = 0; i < ACC_MAX_TARGETS; i++) q.t[i] = i < gpxAcc.set->n ? gpxAcc.res.t_s[i] : -1.0f;
      q.vmax_kmh = gpxAcc.res.v_max_kmh;
      gpxRecentHead = (uint8_t)((gpxRecentHead + 1) % GPX_RECENT_N);
      if (gpxRecentN < GPX_RECENT_N) gpxRecentN++;
    }
    if (acc_result_counts(&gpxAcc.res)) {
      int s = gpxAcc.set->mph ? 0 : 1;
      for (uint8_t i = 0; i < gpxAcc.set->n; i++)
        if (gpxAcc.res.t_s[i] >= 0.0f && (gpxAccBest[s][i] < 0.0f || gpxAcc.res.t_s[i] < gpxAccBest[s][i])) { gpxAccBest[s][i] = gpxAcc.res.t_s[i]; improved = true; }
    }
  }
  portEXIT_CRITICAL(&gpxAccMux);
  if (!done) return;
  if (gpxAccDiscarded) { /* v1.0.58-M9N-35 CHANGE 3 */
    gpxAccDiscarded = false;
    Serial.printf("[ACC] run ignored: no target reached (max %.0f km/h, %.0f m)\n", (double)gpxAcc.res.v_max_kmh, (double)gpxAcc.res.dist_m);
    return;
  }
  if (!gpxAccSavePending) { /* the writer takes it within GPX_WRITER_TICK_MS; a second run inside that window is not saved */
    gpxAccSaveRes = gpxAccLast;
    gpxAccSaveMph = gpxAcc.set->mph;
    /* v1.0.57-M9N-35 CHANGE 6 — trace id, start time in the trace's time base, measured rate */
    snprintf(gpxAccSaveId, sizeof gpxAccSaveId, "%s", gpxTrId);
    gpxAccSaveT0 = (float)(gpxAcc.t0_ms - (double)gpxTrP1);
    gpxAccSaveRate = (gpxTrCount > 1 && gpxTrLast > gpxTrFirst) ? (float)(gpxTrCount - 1) * 1000.0f / (float)(gpxTrLast - gpxTrFirst) : rate_hz;
    gpx_utc_t u;
    if (year >= 2020) { gpx_utc_from_pvt(&u, year, mon, day, hh, mm, ss, nano); gpx_fmt_utc(gpxAccSaveUtc, sizeof gpxAccSaveUtc, &u); }
    else snprintf(gpxAccSaveUtc, sizeof gpxAccSaveUtc, "no-time");
    gpxAccSavePending = true;
  }
  if (improved) gpxAccBestDirty = true;
  const acc_result_t &r = gpxAccLast;
  Serial.printf("[ACC] run %lu: %s %.2f %s %.2f %s %.2f %s %.2f %s %.2f %s %.2f | max %.0f km/h, %.0f m, %.2f s%s%s\n",
                (unsigned long)gpxAccRuns, gpxAcc.set->t[0].label, r.t_s[0], gpxAcc.set->t[1].label, r.t_s[1], gpxAcc.set->t[2].label, r.t_s[2],
                gpxAcc.set->t[3].label, r.t_s[3], gpxAcc.set->t[4].label, r.t_s[4], gpxAcc.set->t[5].label, r.t_s[5],
                r.v_max_kmh, r.dist_m, r.duration_s, r.aborted ? " ABORTED" : "", r.low_rate ? " LOW-RATE" : "");
}

void gpxAccelView(gpx_acc_view_t *v) {
  portENTER_CRITICAL(&gpxAccMux);
  const acc_set_t *set = gpxAcc.set;
  /* v1.1.27-M9N-35 CHANGE 2 — a units change that is still waiting for a GPS epoch (gpxAccelFeed() applies it)
     is shown at once: the labels, the unit and the bests come from the set that was asked for, and the last
     run, which belongs to the other set, is blanked. With no GPS messages at all the TIMER screen used to stay
     on the old set for as long as the receiver was silent. The timer itself is still switched by the feed. */
  bool pend = false;
  const int8_t req = gpxAccUnitReq;
  if (req >= 0) {
    const acc_set_t *want = req ? &ACC_SET_KMH : &ACC_SET_MPH;
    if (want != set) { set = want; pend = true; }
  }
  v->phase = (uint8_t)gpxAcc.phase;
  v->fix_ok = gpxAccOk;
  v->mph = set ? set->mph : true;
  v->n = set ? set->n : 0;
  v->speed_kmh = gpxAccSpeed;
  v->elapsed_s = acc_elapsed(&gpxAcc, gpxAccItow);
  v->has_last = !pend && (gpxAccHasLast || gpxAcc.phase == ACC_RUNNING); /* v1.1.27-M9N-35 CHANGE 2 */
  const acc_result_t &r = (gpxAcc.phase == ACC_RUNNING) ? gpxAcc.res : gpxAccLast;
  int s = v->mph ? 0 : 1;
  for (uint8_t i = 0; i < ACC_MAX_TARGETS; i++) {
    bool in = set && i < set->n;
    v->label[i] = in ? set->t[i].label : "";
    v->last[i] = (in && !pend) ? r.t_s[i] : -1.0f; /* v1.1.27-M9N-35 CHANGE 2 */
    v->v_at[i] = (in && !pend) ? r.v_kmh[i] : 0.0f;
    v->best[i] = in ? gpxAccBest[s][i] : -1.0f;
  }
  v->vmax_kmh = r.v_max_kmh;
  v->aborted = r.aborted; v->low_rate = r.low_rate; v->grade_valid = r.grade_valid; v->grade_pct = r.grade_pct;
  v->runs = gpxAccRuns;
  portEXIT_CRITICAL(&gpxAccMux);
}

/* v1.0.91-M9N-35 CHANGE 3 — newest first; a copy under the mux, so the UI task never reads a half-written entry. */
uint8_t gpxAccelRecent(gpx_acc_run_t *out, uint8_t max) {
  uint8_t n = 0;
  portENTER_CRITICAL(&gpxAccMux);
  for (uint8_t i = 0; i < gpxRecentN && n < max; i++) {
    uint8_t k = (uint8_t)((gpxRecentHead + GPX_RECENT_N - 1 - i) % GPX_RECENT_N);
    out[n++] = gpxRecent[k];
  }
  portEXIT_CRITICAL(&gpxAccMux);
  return n;
}

/* v1.1.27-M9N-35 CHANGE 1 — a target's label in either set, for a listed run timed with the set that is not current. */
const char *gpxAccelLabel(bool mph, uint8_t i) {
  const acc_set_t &s = mph ? ACC_SET_MPH : ACC_SET_KMH;
  return i < s.n ? s.t[i].label : "";
}

/* v1.0.57-M9N-35 CHANGE 6 — moves the trace samples gathered since the last call to GPX_RUNS_DIR/<id>.csv. */
static void gpxTraceDrain(void) {
  static gpx_tr_t buf[GPX_TR_N]; /* writer task only; static: off its stack */
  char id[24];
  bool fresh;
  portENTER_CRITICAL(&gpxAccMux);
  uint16_t n = gpxTrN;
  memcpy(buf, gpxTr, n * sizeof buf[0]);
  gpxTrN = 0;
  memcpy(id, gpxTrId, sizeof id);
  fresh = gpxTrFresh; gpxTrFresh = false;
  portEXIT_CRITICAL(&gpxAccMux);
  bool discard = gpxTrDiscard;
  if (!id[0] || (!n && !fresh && !discard)) return;
  char path[64], line[32];
  snprintf(path, sizeof path, GPX_RUNS_DIR "/%s.csv", id);
  if (discard) { /* v1.0.58-M9N-35 CHANGE 3 — ignored run: its trace goes */
    xSemaphoreTake(gpxCardMx, portMAX_DELAY);
    if (SD.exists(path)) SD.remove(path);
    xSemaphoreGive(gpxCardMx);
    portENTER_CRITICAL(&gpxAccMux);
    if (gpxAcc.phase != ACC_RUNNING && strcmp(gpxTrId, id) == 0) gpxTrId[0] = 0;
    gpxTrDiscard = false;
    portEXIT_CRITICAL(&gpxAccMux);
    return;
  }
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  File f = SD.open(path, fresh ? FILE_WRITE : FILE_APPEND);
  if (f) {
    if (fresh) f.print("ms,kmh\n");
    /* v1.0.75-M9N-35 BUG FIX 1 — snprintf returns the length it WANTED, so a truncated line would have
       made f.write() read past the 32 byte buffer. Every other formatting site in this file already
       tests the return the same way; this one did not. Not reachable from real GPS speed (it needs a
       float near 1e19 to overflow), which is why it survived: the point is the missing test, not the
       odds. A line that does not fit is dropped rather than written short. */
    for (uint16_t i = 0; i < n; i++) {
      int k = snprintf(line, sizeof line, "%ld,%.2f\n", (long)buf[i].ms, (double)buf[i].kmh);
      if (k > 0 && k < (int)sizeof line) f.write((const uint8_t *)line, (size_t)k);
    }
    f.close();
  }
  xSemaphoreGive(gpxCardMx);
}

/* Writer-task side: runs CSV + best times. Card mutex taken here. */
static void gpxAccWriterWork(void) {
  /* v1.6.1-35-M9N BUG FIX 2 — was a drain on every pass. Every GPX_TRACE_MS now (the 64-sample buffer holds 2.5 s at
     25 Hz), and at once when a run has ended. savePending is read once, before the drain: a run ending between the
     two would otherwise have its line written, and its trace closed, with the last samples still in RAM. */
  static uint32_t traceAt = 0;
  const bool savePending = gpxAccSavePending;
  if (savePending || gpxTrDiscard || millis() - traceAt >= GPX_TRACE_MS) {
    traceAt = millis();
    gpxTraceDrain(); /* v1.0.57-M9N-35 CHANGE 6 — the last samples go in before the run line */
  }
  if (savePending) {
    const acc_set_t *set = gpxAccSaveMph ? &ACC_SET_MPH : &ACC_SET_KMH;
    const char *path = gpxAccSaveMph ? GPX_DIR "/runs_mph.csv" : GPX_DIR "/runs_kmh.csv";
    char line[400];
    xSemaphoreTake(gpxCardMx, portMAX_DELAY);
    bool fresh = !SD.exists(path);
    if (!fresh) { /* v1.0.57-M9N-35 CHANGE 6 — a file from before v1.0.57 (no id column) is kept as runs_xxx_old<k>.csv */
      File h = SD.open(path, FILE_READ);
      String first = h ? h.readStringUntil('\n') : String();
      if (h) h.close();
      if (first.indexOf(",id,") < 0) {
        char old[64];
        for (int k = 1; k < 10; k++) {
          snprintf(old, sizeof old, GPX_DIR "/runs_%s_old%d.csv", gpxAccSaveMph ? "mph" : "kmh", k);
          if (!SD.exists(old)) { if (SD.rename(path, old)) { fresh = true; Serial.printf("[ACC] old runs file kept as %s\n", old); } break; }
        }
      }
    }
    File f = SD.open(path, FILE_APPEND);
    if (f) {
      if (fresh) { int n = acc_csv_header(line, sizeof line, set); if (n > 0 && n < (int)sizeof line) f.write((const uint8_t *)line, (size_t)n); }
      int n = acc_csv_line(line, sizeof line, set, &gpxAccSaveRes, gpxAccSaveUtc, gpxAccSaveId, gpxAccSaveT0, gpxAccSaveRate); /* v1.0.57-M9N-35 CHANGE 6 */
      if (n > 0 && n < (int)sizeof line) f.write((const uint8_t *)line, (size_t)n);
      f.close();
      Serial.printf("[ACC] run saved to %s\n", path);
    } else Serial.printf("[ACC] %s not written\n", path);
    xSemaphoreGive(gpxCardMx);
    portENTER_CRITICAL(&gpxAccMux);
    if (gpxAcc.phase != ACC_RUNNING) gpxTrId[0] = 0; /* trace finished */
    portEXIT_CRITICAL(&gpxAccMux);
    gpxAccSavePending = false;
  }
  if (gpxAccBestDirty) { gpxAccBestDirty = false; gpxAccSaveBest(); }
}


/* Creates the file: header + tail. Card mutex held by the caller. */
static bool gpxOpenFile(void) {
  /* v1.0.69-M9N-35 CHANGE 3 — GPX_NAME_PREFIX is "SIM_" in the simulator build and empty otherwise,
     so an invented drive is obvious in the RIDES list and on the card. gpxDropRide() and gpxNameOk()
     both accept it (suffix test and [alnum_-.] respectively), so delete and download are unaffected. */
  snprintf(gpxPath, sizeof gpxPath, "%s/" GPX_NAME_PREFIX "%s.gpx", GPX_DIR, gpxStem);
  for (int k = 1; k < 100 && SD.exists(gpxPath); k++) snprintf(gpxPath, sizeof gpxPath, "%s/" GPX_NAME_PREFIX "%s_%d.gpx", GPX_DIR, gpxStem, k);
  File gpxFile = SD.open(gpxPath, FILE_WRITE);
  if (!gpxFile) return false;
  char hdr[512];
  gpx_utc_t t; memset(&t, 0, sizeof t);
  sscanf(gpxStem, "%4hu%2hhu%2hhu_%2hhu%2hhu%2hhu", &t.year, &t.mon, &t.day, &t.hh, &t.mm, &t.ss);
  int n = gpx_fmt_header(hdr, sizeof hdr, gpxStem, gpxCreator, &t);
  /* v1.0.75-M9N-35 BUG FIX 2 — n >= sizeof hdr means truncated, and writing n bytes would run past the
     buffer. It cannot happen with today's inputs (about 330 B of fixed text, a creator capped at 48 and
     a 15 character stem, against 512), but the test was missing and the file is the deliverable. */
  /* v1.0.88-M9N-35 CHANGE 3 — a header or tail that does not make it to the card (full card, pulled card) used to
     leave an empty or headerless file behind on every attempt; it is removed before the failure is reported. */
  if (n <= 0 || n >= (int)sizeof hdr || gpxFile.write((const uint8_t *)hdr, (size_t)n) != (size_t)n) { gpxFile.close(); SD.remove(gpxPath); return false; }
  gpxTailPos = (uint32_t)n;
  if (gpxFile.write((const uint8_t *)GPX_TAIL, GPX_TAIL_LEN) != GPX_TAIL_LEN) { gpxFile.close(); SD.remove(gpxPath); return false; }
  gpxFile.close();
  gpxFileOpen = true;
  gpxFilePoints = 0;
  Serial.printf("[GPX] file %s opened\n", gpxPath);
  return true;
}

/* Writes pending text over the tail and the tail again; the file is valid before and after.
   Card mutex held by the caller. (v1.0.49-M9N-35 CHANGE 1 — open "r+" / close per flush, so the one
   SD file slot is free between flushes for the web server.) */
static bool gpxAppendOnce(const char *buf, size_t len) {
  File f = SD.open(gpxPath, "r+");
  if (!f) return false;
  /* v1.0.88-M9N-35 CHANGE 2 — the tail position moves only once points and tail are both written, so a retry
     after a failed tail write starts from the same place (it used to advance between the two writes). */
  bool ok = f.seek(gpxTailPos) && f.write((const uint8_t *)buf, len) == len && f.write((const uint8_t *)GPX_TAIL, GPX_TAIL_LEN) == GPX_TAIL_LEN;
  f.close();
  if (ok) gpxTailPos += len;
  return ok;
}
static bool gpxAppend(const char *buf, size_t len) {
  for (uint8_t a = 0;; a++) {
    if (gpxAppendOnce(buf, len)) return true;
    if (a >= GPX_WRITE_RETRIES) return false;
    Serial.printf("[GPX] write retry %u\n", (unsigned)(a + 1)); /* v1.0.88-M9N-35 CHANGE 2 */
    vTaskDelay(pdMS_TO_TICKS(GPX_WRITE_RETRY_MS));
  }
}

static void gpxCloseFile(void) {
  if (!gpxFileOpen) return;
  gpxFileOpen = false;
  Serial.printf("[GPX] file %s closed, %lu points\n", gpxPath, (unsigned long)gpxFilePoints);
}

/* v1.0.88-M9N-35 CHANGE 3 — into or out of CARD FULL. Called with no mutex held (writer task). Into: logging off,
   the file closed (it is valid: every flush leaves the tail in place), pending points dropped, card left mounted so
   the page can delete rides. Out of: same reset as a remount, logging back to what the user chose. */
static void gpxCardSetFull(bool full) {
  gpxCardFull = full;
  if (full) {
    gpxLogOn = false;
    gpxState = GPX_ST_FULL;
    xSemaphoreTake(gpxCardMx, portMAX_DELAY);
    gpxCloseFile();
    gpxStemSet = false; gpxFirstPointInFile = true;
    xSemaphoreGive(gpxCardMx);
    xSemaphoreTake(gpxPendMx, portMAX_DELAY);
    gpx_pending_clear(&gpxPend);
    xSemaphoreGive(gpxPendMx);
    gpx_pending_clear(&gpxFlushing);
    Serial.printf("[GPX] card full (%lu MB free, %u MB needed): logging off until rides are deleted\n", (unsigned long)gpxCardFreeMb, (unsigned)GPX_CARD_MIN_FREE_MB);
  } else {
    gpxState = GPX_ST_WAITFIX;
    gpx_decide_init(&gpxDec); /* gpsTask is not in the decider: gpxLogOn has been false since the card filled */
    gpxLogOn = gpxLogWanted;
    /* v1.0.89-M9N-35 CHANGE 1 — the flush that filled the card wrote its points but not the tail, and the repair
       pass only ran on a mount, so that file stayed unterminated until the next power cycle. Now that there is
       room for a tail again, the writer walks the folder on its next beat. */
    gpxRepairReq = true;
    Serial.printf("[GPX] card has space again (%lu MB free): logging %s\n", (unsigned long)gpxCardFreeMb, gpxLogOn ? "on" : "off");
  }
}

/* v1.0.88-M9N-35 CHANGE 2 / 3 — a flush failed after its retries. If the card still answers and is simply full,
   that is CARD FULL and the mount is kept; anything else is treated as the card gone (unmount, remount in 5 s). */
static void gpxWriteFailed(void) {
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  uint64_t tot = SD.totalBytes(), used = SD.usedBytes();
  xSemaphoreGive(gpxCardMx);
  if (tot) {
    gpxCardTotMb = (uint32_t)(tot >> 20);
    gpxCardFreeMb = (uint32_t)(tot > used ? (tot - used) >> 20 : 0);
    gpxCardFreeAt = millis();
    if (gpxCardFreeMb < GPX_CARD_MIN_FREE_MB) { gpxCardSetFull(true); return; }
  }
  gpxCardGone("write failed"); /* v1.0.64-M9N-35 CHANGE 5 — was GPX_ST_ERR until the next TOTAL reset */
}

/* v1.0.88-M9N-35 CHANGE 1 — one file: true if it was changed or removed. Card mutex held by the caller. */
static bool gpxRepairOne(const char *path) {
  File f = SD.open(path, "r+");
  if (!f) { Serial.printf("[GPX] %s: could not open to check it\n", path); return false; }
  uint32_t sz = f.size();
  if (sz >= GPX_TAIL_LEN) {
    char t[GPX_TAIL_LEN];
    if (f.seek(sz - GPX_TAIL_LEN) && f.read((uint8_t *)t, GPX_TAIL_LEN) == GPX_TAIL_LEN && memcmp(t, GPX_TAIL, GPX_TAIL_LEN) == 0) { f.close(); return false; } /* intact */
  }
  uint32_t n = sz < sizeof gpxRepairBuf ? sz : (uint32_t)sizeof gpxRepairBuf, at = sz - n;
  if (!f.seek(at) || f.read(gpxRepairBuf, n) != n) { f.close(); Serial.printf("[GPX] %s: unterminated, could not read it\n", path); return false; }
  int32_t p = -1;
  for (int32_t i = (int32_t)n - 8; i >= 0; i--) if (memcmp(gpxRepairBuf + i, "</trkpt>", 8) == 0) { p = i + 8; break; }
  if (p < 0) {
    f.close();
    if (at) { Serial.printf("[GPX] %s: unterminated, no point in the last %lu B, left alone\n", path, (unsigned long)n); return false; }
    SD.remove(path); /* the whole file was read: no complete point in it */
    Serial.printf("[GPX] %s: unterminated and empty, removed\n", path);
    return true;
  }
  if ((uint32_t)p < n && gpxRepairBuf[p] == '\n') p++;
  uint32_t end = at + (uint32_t)p;
  bool ok = f.seek(end) && f.write((const uint8_t *)GPX_TAIL, GPX_TAIL_LEN) == GPX_TAIL_LEN;
  uint32_t left = sz > end + GPX_TAIL_LEN ? sz - (end + GPX_TAIL_LEN) : 0; /* what the partial flush left past the new tail */
  memset(gpxRepairBuf, '\n', sizeof gpxRepairBuf);
  while (ok && left) {
    uint32_t c = left < sizeof gpxRepairBuf ? left : (uint32_t)sizeof gpxRepairBuf;
    ok = f.write(gpxRepairBuf, c) == c;
    left -= c;
  }
  f.close();
  Serial.printf("[GPX] %s: unterminated (%lu B), tail written at %lu B%s\n", path, (unsigned long)sz, (unsigned long)end, ok ? "" : " - write failed");
  return ok;
}
/* v1.0.88-M9N-35 CHANGE 1 — every .gpx in /ALTURA, in batches of names so no directory handle is open while a
   file is (max_files is 1), the mutex released between files. Writer task, once per mount. */
static void gpxRepairFiles(void) {
  uint16_t sent = 0, fixed = 0, seenAll = 0;
  for (int pass = 0; pass < 64; pass++) {
    int found = 0; uint16_t seen = 0; bool more = false;
    xSemaphoreTake(gpxCardMx, portMAX_DELAY);
    DIR *d = opendir(GPX_MNT GPX_DIR);
    if (d) {
      struct dirent *e;
      while ((e = readdir(d)) != NULL) {
        if (e->d_type == DT_DIR) continue;
        if (seen++ < sent) continue;
        if (found == GPX_REPAIR_BATCH) { more = true; break; }
        size_t l = strlen(e->d_name);
        if (l > 4 && l < sizeof gpxRepairNames[0] && strcmp(e->d_name + l - 4, ".gpx") == 0) snprintf(gpxRepairNames[found++], sizeof gpxRepairNames[0], "%s", e->d_name);
        else sent++; /* not a ride: skipped, but it still counts as seen for the next pass */
      }
      closedir(d);
    }
    xSemaphoreGive(gpxCardMx);
    for (int i = 0; i < found; i++) {
      char path[56];
      snprintf(path, sizeof path, GPX_DIR "/%s", gpxRepairNames[i]);
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      if (gpxSdMounted && !(gpxFileOpen && strcmp(path, gpxPath) == 0) && gpxRepairOne(path)) fixed++;
      xSemaphoreGive(gpxCardMx);
      seenAll++;
      vTaskDelay(1);
    }
    sent = (uint16_t)(sent + found);
    if (!more || !found) break;
  }
  Serial.printf("[GPX] ride files checked: %u, repaired %u\n", (unsigned)seenAll, (unsigned)fixed);
  if (fixed) gpxCardReq = true;
}

/* Writer task: swaps the pending buffer out from under gpsTask, then does the card I/O without holding
   the pending lock. The file stays valid between flushes: points are written over the previous tail
   and the tail is written again. */
static void gpxWriterTask(void *) {
  for (;;) {
    vTaskDelay(pdMS_TO_TICKS(GPX_WRITER_TICK_MS)); /* v1.6.1-35-M9N BUG FIX 2 — was 250 */
    /* v1.0.68-M9N-35 CHANGE 1 — an upload that stops part way (client out of range, phone asleep, Wi-Fi
       dropped) does not always reach UPLOAD_FILE_ABORTED or gpxHandleUpdateDone(), and gpxOtaBusy gates
       gpxLoggerFix(), the accel feed and this whole loop. Without this the unit would look normal with
       logging and all card work dead until a power cycle. */
    if (gpxOtaBusy && millis() - gpxOtaAt > GPX_OTA_STALL_MS) {
      Serial.println("[GPX] firmware upload stalled: logging resumes");
      if (gpxOtaStarted && gpxUpdCard) { gpxUpdDiscard(); gpxOtaStarted = false; } /* v1.6.0-35-M9N CHANGE 1 */
      else if (gpxOtaStarted) { Update.abort(); gpxOtaStarted = false; } /* the web task is blocked on a read, not in Update.write() */
      gpxOtaBusy = false;
    }
    if (gpxOtaBusy) continue; /* v1.0.61-M9N-35 CHANGE 1 — no card work during a firmware upload */
    if (!gpxSdMounted) {
      gpxAccSavePending = false; gpxTrId[0] = 0;
      if (gpxAccBestDirty) { gpxAccBestDirty = false; gpxAccSaveBest(); }
      /* v1.0.66-M9N-35 CHANGE 1 — a card put back in: try to mount it here, on the same 5 s beat as the card
         watch. Until v1.0.65 the only caller of gpxSdRetry() was open_wifi_cb(), so a card that came back
         stayed unmounted and logging stayed off until the GPX LOG screen was opened. */
      if (millis() - gpxCardWatchAt >= GPX_CARD_WATCH_MS) { gpxCardWatchAt = millis(); gpxSdRetry(); }
      continue;
    }
    /* v1.0.64-M9N-35 CHANGE 5 — the card can be pulled while the unit runs (no card-detect line on this board):
       check every GPX_CARD_WATCH_MS when nothing else is in flight, unmount, say NO CARD, logging off.
       v1.0.73-M9N-35 BUG FIX 4 — SD.cardType() returns the value cached at mount; it does not touch the
       card and keeps answering SD/SDHC after the card is pulled, so this beat never detected anything.
       Removal was in fact being caught by the next write failing, which is why the bench timed it at
       15-30 s and not the 5 s the beat promises. SD.exists() does a real directory lookup, so it has to
       reach the card: one or two sectors, usually cached, under the same mutex as everything else. */
    if (millis() - gpxCardWatchAt >= GPX_CARD_WATCH_MS) {
      gpxCardWatchAt = millis();
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      uint8_t ct = SD.cardType();
      bool there = ct != CARD_NONE && ct != CARD_UNKNOWN && SD.exists(GPX_DIR);
      xSemaphoreGive(gpxCardMx);
      /* v1.0.88-M9N-35 CHANGE 2 — GPX_CARD_MISS_N misses in a row before the card is declared gone */
      if (!there) {
        if (++gpxCardMiss >= GPX_CARD_MISS_N) { gpxCardMiss = 0; gpxCardGone("removed"); continue; }
        Serial.printf("[GPX] card check missed (%u of %u)\n", (unsigned)gpxCardMiss, (unsigned)GPX_CARD_MISS_N);
      } else gpxCardMiss = 0;
    }
    if (gpxRepairReq) { gpxRepairReq = false; gpxRepairFiles(); } /* v1.0.88-M9N-35 CHANGE 1 */
    /* v1.0.67-M9N-35 CHANGE 2 — the free-space scan walks the FAT and can run longer than the 800 ms it takes
       to fill the pending buffer at 5 Hz, so points were dropped once a minute while recording. It now runs
       only when the GPX LOG screen asks for it (gpxCardReq) or when the car is stopped, never on a timer
       under way. v1.0.57 CHANGE 2 had moved it off the UI and web tasks; this takes it off the flush path. */
    /* v1.0.89-M9N-35 CHANGE 2 — while CARD FULL the decider is frozen, so its moving flag could hold the rescan
       off indefinitely; full means nothing is being logged, so the 60 s rescan runs regardless of it. */
    if (gpxCardReq || ((gpxCardFull || !gpxDec.moving) && millis() - gpxCardFreeAt > 60000u)) {
      gpxCardReq = false;
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      uint64_t tot = SD.totalBytes(), used = SD.usedBytes();
      xSemaphoreGive(gpxCardMx);
      gpxCardTotMb = (uint32_t)(tot >> 20);
      gpxCardFreeMb = (uint32_t)(tot > used ? (tot - used) >> 20 : 0);
      gpxCardFreeAt = millis();
      /* v1.0.88-M9N-35 CHANGE 3 — into CARD FULL below the floor, out of it once rides have been deleted */
      bool full = gpxCardTotMb != 0 && gpxCardFreeMb < GPX_CARD_MIN_FREE_MB;
      if (full != gpxCardFull) gpxCardSetFull(full);
    }
    gpxAccWriterWork(); /* v1.0.49-M9N-35 CHANGE 1 */
    if (gpxCardFull) continue; /* v1.0.88-M9N-35 CHANGE 3 — nothing to flush: gpxLoggerFix() queues nothing while full */
    if (gpxNewFileReq) {
      gpxNewFileReq = false;
      xSemaphoreTake(gpxPendMx, portMAX_DELAY);
      gpx_pending_t tmp = gpxPend; gpxPend = gpxFlushing; gpxFlushing = tmp; gpx_pending_clear(&gpxPend); /* v1.0.74-M9N-35 BUG FIX 3 — clears points too */
      gpxStemSet = false; gpxFirstPointInFile = true;
      xSemaphoreGive(gpxPendMx);
      xSemaphoreTake(gpxCardMx, portMAX_DELAY);
      if (gpxFileOpen && gpxFlushing.len && gpxAppend(gpxFlushing.buf, gpxFlushing.len)) gpxFilePoints += gpxFlushing.points; /* last points of the old file */
      gpx_pending_clear(&gpxFlushing);
      gpxCloseFile();
      xSemaphoreGive(gpxCardMx);
      if (gpxState == GPX_ST_REC) gpxState = GPX_ST_WAITFIX;
      continue;
    }
    uint32_t now = millis();
    bool due;
    xSemaphoreTake(gpxPendMx, portMAX_DELAY);
    due = gpxPend.len && (gpxPend.len >= GPX_FLUSH_FILL || now - gpxLastFlushMs >= GPX_FLUSH_MS);
    if (due) { gpx_pending_t tmp = gpxPend; gpxPend = gpxFlushing; gpxFlushing = tmp; gpx_pending_clear(&gpxPend); }
    xSemaphoreGive(gpxPendMx);
    if (!due) continue;
    gpxLastFlushMs = now;
    xSemaphoreTake(gpxCardMx, portMAX_DELAY);
    bool ok = gpxFileOpen || gpxOpenFile();
    if (ok && gpxFlushing.has_split) { /* v1.0.64-M9N-35 CHANGE 4 — a long stop ends this file inside this buffer */
      ok = gpxFlushing.split == 0 || gpxAppend(gpxFlushing.buf, gpxFlushing.split);
      if (ok) {
        gpxFilePoints += gpxFlushing.split_points;
        gpxFlushCount++;
        gpxCloseFile();
        snprintf(gpxStem, sizeof gpxStem, "%s", gpxFlushing.split_stem);
        gpxStemSet = true;
        ok = gpxOpenFile();
        if (ok) {
          size_t rest = gpxFlushing.len - gpxFlushing.split;
          ok = rest == 0 || gpxAppend(gpxFlushing.buf + gpxFlushing.split, rest);
          if (ok) { gpxFilePoints += gpxFlushing.points - gpxFlushing.split_points; gpxFlushCount++; }
        }
      }
    } else if (ok) {
      ok = gpxAppend(gpxFlushing.buf, gpxFlushing.len);
      if (ok) { gpxFilePoints += gpxFlushing.points; gpxFlushCount++; }
    }
    if (ok) gpxState = GPX_ST_REC;
    else {
      gpxWriteErrs++;
      Serial.printf("[GPX] write error (%lu)\n", (unsigned long)gpxWriteErrs);
      gpxCloseFile();
      xSemaphoreGive(gpxCardMx);
      gpx_pending_clear(&gpxFlushing);
      gpxWriteFailed(); /* v1.0.88-M9N-35 CHANGE 2 / 3 — card full, or card gone (was gpxCardGone() straight away) */
      continue;
    }
    gpx_pending_clear(&gpxFlushing);
    xSemaphoreGive(gpxCardMx);
  }
}

void gpxLoggerStatus(char *buf, size_t n) {
  switch (gpxState) {
    case GPX_ST_NOCARD: snprintf(buf, n, "NO CARD"); break;
    case GPX_ST_WAITFIX: snprintf(buf, n, gpxLogOn ? (gpxDec.moving ? "WAIT FIX" : "READY") : "LOG OFF"); break; /* v1.0.64-M9N-35 CHANGE 2 */
    case GPX_ST_REC: snprintf(buf, n, gpxLogOn ? "REC %lu" : "LOG OFF", (unsigned long)(gpxFilePoints + gpxPend.points)); break;
    case GPX_ST_FULL: snprintf(buf, n, "CARD FULL"); break; /* v1.0.88-M9N-35 CHANGE 3 */
    default: snprintf(buf, n, "SD ERR"); break;
  }
}

static void gpxListFiles(void) {
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  DIR *dir = opendir(GPX_MNT GPX_DIR); /* v1.0.59-M9N-35 CHANGE 1 */
  if (!dir) { Serial.println("[GPX] no " GPX_DIR " folder"); xSemaphoreGive(gpxCardMx); return; }
  uint32_t count = 0;
  struct dirent *e;
  while ((e = readdir(dir)) != NULL) {
    if (e->d_type == DT_DIR) continue;
    char path[80]; struct stat st;
    snprintf(path, sizeof path, GPX_MNT GPX_DIR "/%s", e->d_name);
    Serial.printf("[GPX]   %s  %lu bytes\n", e->d_name, stat(path, &st) == 0 ? (unsigned long)st.st_size : 0ul);
    count++;
  }
  closedir(dir);
  Serial.printf("[GPX] %lu file(s) in " GPX_DIR "\n", (unsigned long)count);
  xSemaphoreGive(gpxCardMx);
}

void gpxLoggerLoop(void) {
  static uint32_t lastLine = 0;
  { /* v1.0.58-M9N-35 CHANGE 4 — a new heap low under 10 KB: note when, on which screen, after which web request */
    static uint32_t lowSeen = 10240;
    uint32_t mn = heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (mn < lowSeen) {
      lowSeen = mn;
      snprintf(gpxLowNote, sizeof gpxLowNote, "lowest at: %lu B, %lu s, screen %s, last web %s%s", (unsigned long)mn,
               (unsigned long)(millis() / 1000u), gpxScreenName(), gpxLastUri, gpxApUp ? "" : " (hotspot off)");
      Serial.printf("[GPX] %s\n", gpxLowNote);
    }
  }
  gpxOtaConfirmTick(); /* v1.0.50-M9N-35 CHANGE 1 */
  static char cmd[12]; static uint8_t cn = 0; /* v1.7.0-35-M9N CHANGE 1 — was 8, one short of "K" and six digits with room to see a seventh */
  while (Serial.available()) {
    char ch = (char)Serial.read();
    if (ch == '\r') continue;
    if (ch != '\n') { if (cn < sizeof cmd - 1) cmd[cn++] = ch; continue; }
    cmd[cn] = 0; cn = 0;
    if (cmd[0] == 'L' && cmd[1] == 0) gpxListFiles();
    else if (cmd[0] == 'S' && cmd[1] == 0) lastLine = 0; /* print the status line now */
    else if (cmd[0] == 'K') svcSerialCmd(cmd + 1); /* v1.7.0-35-M9N CHANGE 1 — battery service code: K? and K with six digits (service_code.h) */
    else if (cmd[0] == 'H' && (cmd[1] == '0' || cmd[1] == '1') && cmd[2] == 0) gpxHotspotSet(cmd[1] == '1'); /* v1.0.49-M9N-35 — test: hotspot off / on (not saved) */
    else if (cmd[0] == 'M' && (cmd[1] == '0' || cmd[1] == '1') && cmd[2] == 0) { gpxLinkMuteSet(cmd[1] == '1'); Serial.printf("[GPX] link %s\n", cmd[1] == '1' ? "muted until power-off" : "on"); } /* v1.0.49-M9N-35 CHANGE 3 */
    else if (cmd[0] == 'R' && cmd[1] == 0) { Serial.println("[GPX] restart"); Serial.flush(); ESP.restart(); }
    else if (cmd[0] == 'B' && cmd[1] == 0) { gpxCrashPrint(); Serial.printf("[GPX] up %lu s, restart log: %s\n", (unsigned long)(millis() / 1000u), gpxRestartLog); } /* v1.0.91-M9N-35 CHANGE 2 — from cyd-gps: the restart log on demand */
    else if (cmd[0] == 'A' && cmd[1] == 0) { /* v1.0.49-M9N-35 — timer state */
      gpx_acc_view_t v; gpxAccelView(&v);
      Serial.printf("[ACC] phase %u fix %d %s speed %.1f km/h runs %lu | last %.2f %.2f %.2f %.2f %.2f %.2f | best %.2f %.2f %.2f %.2f %.2f %.2f\n",
                    v.phase, v.fix_ok, v.mph ? "mph" : "km/h", (double)v.speed_kmh, (unsigned long)v.runs,
                    v.last[0], v.last[1], v.last[2], v.last[3], v.last[4], v.last[5], v.best[0], v.best[1], v.best[2], v.best[3], v.best[4], v.best[5]);
    }
#ifdef ALTURA_MEMDIAG
    else if (cmd[0] == 'X' && cmd[1] == 0) alturaMemCycStart(); /* v1.1.31-M9N-35 CHANGE 2 — screen-cycle memory diagnostic */
#endif
  }
  uint32_t now = millis();
  if (now - lastLine >= 10000u) {
    lastLine = now;
    char st[16]; gpxLoggerStatus(st, sizeof st);
    Serial.printf("[GPX] %s | file %s pts %lu pend %lu B flushes %lu drops %lu errs %lu notime %lu | decide acc %lu q %lu still %lu dist %lu jump %lu seg %lu | int free %lu min %lu | ap %s clients %u | stack left web %lu gps %lu wr %lu fl %lu loop %lu B\n", /* v1.0.54-M9N-35 CHANGE 2 — stack left; v1.1.16-M9N-35 CHANGE 1 — all five tasks, 0 = no handle */
                  st, gpxFileOpen ? gpxPath : "-", (unsigned long)gpxFilePoints, (unsigned long)gpxPend.len, (unsigned long)gpxFlushCount,
                  (unsigned long)gpxDrops, (unsigned long)gpxWriteErrs, (unsigned long)gpxNoTime,
                  (unsigned long)gpxDec.n_accept, (unsigned long)gpxDec.n_quality, (unsigned long)gpxDec.n_still, (unsigned long)gpxDec.n_dist,
                  (unsigned long)gpxDec.n_jump, (unsigned long)gpxDec.n_seg,
                  (unsigned long)heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  (unsigned long)heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
                  gpxApUp ? "up" : "off", (unsigned)WiFi.softAPgetStationNum(),
                  gpxStackLeft(gpxWebTaskH), gpxStackLeft(gpxExtGpsH), gpxStackLeft(gpxWriterTaskH),
                  gpxStackLeft(gpxExtFlushH), gpxStackLeft(gpxExtLoopH)); /* v1.1.16-M9N-35 CHANGE 1 */
  }
}

void gpxHeapTrace(const char *tag) { gpxHeap(tag); } /* v1.0.45-M9N-35 CHANGE 1 */
bool gpxSdOk(void) { return gpxSdMounted; }

/* v1.0.64-M9N-35 CHANGE 5 — the card is gone (pulled, or a write failed): unmount it, drop whatever was pending
   and switch logging off. gpxLogWanted is kept, so logging comes back by itself when a card is found again. */
static void gpxCardGone(const char *why) {
  gpxSdMounted = false;
  gpxLogOn = false;
  gpxState = GPX_ST_NOCARD;
  gpxFileOpen = false;
  gpxStemSet = false;
  gpxFirstPointInFile = true;
  gpxCardTotMb = 0; gpxCardFreeMb = 0;
  gpxCardFull = false; gpxCardMiss = 0; /* v1.0.88-M9N-35 CHANGE 2 / 3 */
  xSemaphoreTake(gpxPendMx, portMAX_DELAY);
  gpx_pending_clear(&gpxPend);
  xSemaphoreGive(gpxPendMx);
  gpx_pending_clear(&gpxFlushing);
  gpxTrId[0] = 0;
  gpxAccSavePending = false;
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  SD.end();
  xSemaphoreGive(gpxCardMx);
  Serial.printf("[GPX] SD card %s: logging off\n", why);
}

/* v1.0.64-M9N-35 CHANGE 2 — logging on/off. Without a card it is always off and cannot be turned on. */
void gpxLoggingSet(bool on) {
  gpxLogWanted = on;
  /* v1.0.66-M9N-35 CHANGE 3 — the decider saw no fixes while logging was off, so its moving / stopped state and
     its last position are from then. Reset before gpxLogOn goes true: while it is false gpxLoggerFix() returns
     before gpx_decide(), so gpsTask cannot be inside the decider here. */
  if (on && gpxSdMounted && !gpxCardFull) gpx_decide_init(&gpxDec);
  gpxLogOn = on && gpxSdMounted && !gpxCardFull; /* v1.0.88-M9N-35 CHANGE 3 — stays off while the card is full */
  Serial.printf("[GPX] logging %s\n", gpxLogOn ? "on" : (!gpxSdMounted ? "off (no card)" : gpxCardFull ? "off (card full)" : "off"));
}
bool gpxLoggingOn(void) { return gpxLogOn; }

/* v1.0.97-M9N-35 CHANGE 1 — the GPX LOG screen's card refresh, without blocking the UI task.
   open_wifi_cb() called gpxSdRetry() directly. With a card mounted that is instant (the early return
   below), but with no card it runs SD.end() + SD.begin(), measured at about 950 ms on the bench, behind
   an xSemaphoreTake(gpxCardMx, portMAX_DELAY) that can additionally wait on the writer's own card beat.
   The loop task is the LVGL task, so the screen could not be drawn until that returned — every open,
   not just the first. Nothing there needs to be synchronous: the writer task has called gpxSdRetry() on
   its own GPX_CARD_WATCH_MS beat since v1.0.64-M9N-35 CHANGE 5, its loop turns every GPX_WRITER_TICK_MS, and the
   WI-FI screen re-reads the CARD row once a second (v1.0.94-M9N-35 CHANGE 1). So ask instead of doing:
   keep the v1.0.68-M9N-35 CHANGE 2 free-space request exactly as it was, and clear the beat so the
   writer makes any mount attempt on its next pass. */
void gpxCardWatchNudge(void) {
  gpxCardReq = true;   /* v1.0.68-M9N-35 CHANGE 2 — unchanged: keeps the CARD row's free figure current */
  gpxCardWatchAt = 0;  /* v1.0.64-M9N-35 CHANGE 5 beat fires on the writer's next pass */
}

/* v1.0.57-M9N-35 CHANGE 1 — card put in after power-on: mount it when the GPX LOG screen is opened. Loop task. */
void gpxSdRetry(void) {
  /* v1.0.68-M9N-35 CHANGE 2 — with a card already mounted there is nothing to retry, but the caller is the
     GPX LOG screen opening, and since v1.0.67 the free-space scan only runs on request or at a stop. Ask for
     one here so the CARD row is current when the screen is read, however long the car has been moving. */
  if (gpxSdMounted) { gpxCardReq = true; return; }
  if (!gpxCardMx) return;
  /* v1.0.66-M9N-35 CHANGE 1 — called from the writer task as well as the loop task now, and the web task uses
     the card too, so the mount runs under gpxCardMx. */
  xSemaphoreTake(gpxCardMx, portMAX_DELAY);
  SD.end();
  bool ok = SD.begin(GPX_SD_CS, gpxSdSpi, GPX_SD_HZ, "/sd", 1);
  if (!ok) { xSemaphoreGive(gpxCardMx); Serial.println("[GPX] SD retry: no card"); return; }
  SD.mkdir(GPX_DIR);
  SD.mkdir(GPX_RUNS_DIR);
  uint64_t szMb = SD.cardSize() >> 20; /* v1.0.73-M9N-35 BUG FIX 3 — was read after the give, below */
  xSemaphoreGive(gpxCardMx);
  gpxCardTotMb = 0; gpxCardFreeMb = 0; gpxCardReq = true;
  gpxCardFull = false; gpxCardMiss = 0; /* v1.0.88-M9N-35 CHANGE 2 / 3 */
  gpxRepairReq = true;                  /* v1.0.88-M9N-35 CHANGE 1 */
  gpxState = GPX_ST_WAITFIX;
  gpxSdMounted = true;
  gpxCardWatchAt = millis();
  gpx_decide_init(&gpxDec); /* v1.0.66-M9N-35 CHANGE 3 — before gpxLogOn, not after: gpsTask may start feeding fixes the moment it is true */
  gpxLogOn = gpxLogWanted; /* v1.0.64-M9N-35 CHANGE 2 — the card is back: logging resumes by itself */
  Serial.printf("[GPX] SD retry: mounted, %llu MB, logging %s\n", (unsigned long long)szMb, gpxLogOn ? "on" : "off");
}

/* v1.0.57-M9N-35 CHANGE 2 — for the GPX LOG screen: false = no card; tot_mb 0 = not counted yet. */
bool gpxCardInfo(uint32_t *free_mb, uint32_t *tot_mb) {
  *free_mb = gpxCardFreeMb; *tot_mb = gpxCardTotMb;
  return gpxSdMounted;
}
bool gpxCardIsFull(void) { return gpxCardFull; } /* v1.0.88-M9N-35 CHANGE 3 */
const char *gpxApSsid(void) { return gpxSsid; }
uint8_t gpxApClients(void) { return (uint8_t)WiFi.softAPgetStationNum(); }

#endif /* ALTURA_GPX_LOGGER */
