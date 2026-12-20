/* buzzer.cpp — see buzzer.h (v1.0.31-DD43-M9N CHANGE 3) */
#include "buzzer.h"
#include <Arduino.h>

typedef struct { uint16_t freq_hz; uint16_t duration_ms; } ToneStep;

/* Over-limit chime: two tones below the U132's 4 kHz resonance, so it is naturally softer,
   then a long rest — "gentle, periodic". */
static const ToneStep SEQ_OVER_LIMIT[] = { { 2800, 120 }, { 3400, 120 }, { 0, 1100 } };
/* Alarm: double blip at resonance — clearly a different sound, clearly more urgent. */
static const ToneStep SEQ_ALARM[] = { { 4000, 90 }, { 0, 90 }, { 4000, 90 }, { 0, 250 } };
/* Escalated: fast continuous beeping at resonance — the most insistent pattern. */
static const ToneStep SEQ_ESCALATED[] = { { 4000, 60 }, { 0, 60 } };
/* v1.1.2-43-M9N CHANGE 1 — kin-kon, TRANSPOSED UP A PERFECT FOURTH in v1.1.4-43-M9N CHANGE 3.
   DO NOT "CORRECT" THESE BACK TO 2515 / 2270. Those are the measured values and they are not what
   ships. The real Toyota 86640-12070 assembly sounds 2514.5 Hz then 2270.0 Hz — harmonic-product-
   spectrum pitch tracking over two recordings agreed within 0.3 Hz across six note events — but
   both notes sit far below the U132's 4 kHz resonance, which made this the quietest thing the
   buzzer plays, about 17 dB under BUZ_ALARM, and in the housing it was getting lost.
   Multiplying BOTH notes by 4/3 moves them to 3353 / 3027 while preserving everything that makes
   it this chime: the descent, the interval (177.1 cents, against the measured 177.1 — the integer
   rounding drifts it by 0.02 cents, where the ear needs 5 to 10 to notice anything), and the
   340 / 340 / 660 ms cadence that gives
   the real unit's ~1340 ms period. It is the same motif, a fourth higher.
   A fourth and not an octave: the octave (5030 / 4540) models ~2.5 dB louder still, but human
   hearing peaks around 3-4 kHz and falls off above it, so that gain is largely cancelled by the
   ear — and 5 kHz stops sounding like struck metal and starts sounding like a smoke detector.
   Retuning the two notes INDEPENDENTLY to chase resonance would break the interval, which is the
   part people actually recognise. If these ever move again, move both by the same ratio. */
static const ToneStep SEQ_KINKON[] = { { 3353, 340 }, { 3027, 340 }, { 0, 660 } };

static const ToneStep *const SEQS[] = { NULL, SEQ_OVER_LIMIT, SEQ_ALARM, SEQ_ESCALATED, SEQ_KINKON };
static const uint8_t SEQ_LENS[] = { 0, 3, 4, 2, 3 }; /* v1.1.2-43-M9N CHANGE 1 — + kin-kon */

static uint8_t buzPin = 0xFF;
static uint8_t buzLevel = BUZ_OFF;
static uint8_t buzStep = 0;
static uint32_t buzStepAt = 0; /* millis() when the current step started */

static void buzSilence(void) {
  if (buzPin != 0xFF) ledcWriteTone(buzPin, 0); /* duty 0 -> pin LOW -> NPN off (no DC high, per data sheet) */
}

void buzzerInit(uint8_t pin) {
  buzPin = pin;
  /* TRIPWIRE, recorded with the v1.0.32-DD43-M9N audit — this attach shares the LEDC peripheral
     with the display backlight (IO2, ledcAttach(LCD_BL_PIN, BL_PWM_FREQ 1000, BL_PWM_RES 8) in
     setup(), which runs first). The Arduino core maps channels onto timers as
     timer = (channel / 2) % 4, so two channels CAN land on one timer, and a shared timer would be
     reconfigured by the attach below to 4 kHz / 10-bit. applyBrightness() then writes an 8-bit
     duty (cfg.bright * 256 / 100) into a 10-bit range and the backlight sits at about a quarter
     of the brightness asked for.
     Safe on core 4.0.0: it gives a frequency / resolution pair its own timer when no attached
     channel already matches, and 1 kHz / 8-bit never matches 4 kHz / 10-bit. Confirmed on
     hardware 2026-12-10 — the backlight is unchanged. That test is valid with NO buzzer plugged
     in, and was made that way: buzzerInit() runs from setup() regardless, so the LEDC timer is
     configured either way. Nothing here depends on the module being present.
     THE SYMPTOM TO WATCH after any ESP32 core update is a visibly dim screen at boot. The fix is
     then to pin this to a channel on another timer, e.g. ledcAttachChannel(buzPin, 4000, 10, 2)
     (channel 2 -> timer 1), NOT to change the frequency or resolution, which the U132 needs.
     Deliberately not pinned by default: a hardcoded channel encodes that undocumented mapping and
     would be wrong silently if it ever changes, where the automatic allocation at least tries to
     be right, and this failure announces itself on the first boot after a flash. */
  ledcAttach(buzPin, 4000, 10); /* core 4.0.0 API, as the backlight; channel auto-allocated */
  buzSilence();
}

void buzzerStop(void) {
  buzLevel = BUZ_OFF;
  buzStep = 0;
  buzSilence();
}

void buzzerSetLevel(uint8_t level) {
  if (level > BUZ_KINKON) level = BUZ_KINKON; /* v1.1.2-43-M9N CHANGE 1 — was BUZ_ESCALATED */
  if (level == buzLevel) return;
  buzLevel = level;
  buzStep = 0;
  buzStepAt = millis();
  if (buzLevel == BUZ_OFF || buzPin == 0xFF) { buzSilence(); return; }
  ledcWriteTone(buzPin, SEQS[buzLevel][0].freq_hz); /* first step starts at once */
}

void buzzerUpdate(uint32_t nowMs) {
  if (buzLevel == BUZ_OFF || buzPin == 0xFF) return;
  const ToneStep *seq = SEQS[buzLevel];
  if (nowMs - buzStepAt < seq[buzStep].duration_ms) return;
  buzStep = (uint8_t)((buzStep + 1) % SEQ_LENS[buzLevel]);
  buzStepAt = nowMs;
  ledcWriteTone(buzPin, seq[buzStep].freq_hz); /* freq 0 = silence between notes */
}
