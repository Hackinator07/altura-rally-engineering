/* buzzer.h — Altura Driver Display: non-blocking tone engine for the M5Stack Unit Buzzer (U132)
   on GPIO_D IO38. (v1.0.31-DD43-M9N CHANGE 3)
   The U132 is a passive buzzer behind an SS8050 NPN low-side driver with a 4.7 k base pull-down:
   active-HIGH, silent with the pin LOW or floating, 3.3 V logic in, Grove VCC regulated to 3.3 V
   on the module (HT7533), flyback diode on board. Its data sheet forbids a steady DC high level,
   so every stop path here ends in tone 0 -> duty 0 -> pin LOW -> transistor off.
   This module knows nothing about speed, settings or screens: the sketch decides the level
   (audibleTick()) and this file only plays it. No delay(), no tasks, no interrupts — the pattern
   advances inside buzzerUpdate(), called from loop() (~5 ms cadence). */
#pragma once
#include <stdint.h>

#define BUZ_OFF 0u        /* silent */
#define BUZ_OVER_LIMIT 1u /* crossed cfg.limit: gentle two-tone chime, off-resonance = softer */
#define BUZ_ALARM 2u      /* crossed upperWarn(): double blip at the 4 kHz resonance */
#define BUZ_ESCALATED 3u  /* crossed upperWarn() x 1.05: fast continuous beeping */
#define BUZ_KINKON 4u     /* v1.1.2-43-M9N CHANGE 1 — hidden kin-kon chime, 100 km/h. LOWEST
                             priority: the sketch only asks for it when no speed tier wants the
                             buzzer, so it can never delay or mask a real alarm. */

void buzzerInit(uint8_t pin);       /* ledcAttach + silence; call once in setup() */
void buzzerSetLevel(uint8_t level); /* BUZ_*; same level is a no-op, a change restarts its pattern */
void buzzerStop(void);              /* immediate silence (level -> BUZ_OFF) */
void buzzerUpdate(uint32_t nowMs);  /* advance the pattern; cheap no-op while silent */
