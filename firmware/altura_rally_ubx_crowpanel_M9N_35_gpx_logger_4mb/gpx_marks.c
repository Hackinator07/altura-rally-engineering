/* gpx_marks.c — see gpx_marks.h (v1.5.5-35-M9N CHANGE 1) */
/* Compiled only into the GPX-logger variant (-DALTURA_GPX_LOGGER) and the PC tests (-DGPX_HOST_TEST). */
#if defined(ALTURA_GPX_LOGGER) || defined(GPX_HOST_TEST)
#include "gpx_marks.h"
#include <string.h>

void gpx_marks_init(gpx_marks_t *m) { memset(m, 0, sizeof *m); }

void gpx_marks_reset(gpx_marks_t *m) {
  m->go = m->sw0 = m->sw1 = false;
  m->hist = false;
  m->false_ms = 0;
}

void gpx_marks_newfile(gpx_marks_t *m) { m->sw1 = false; }

void gpx_marks_gate(gpx_marks_t *m, bool gate, uint32_t now_ms, const gpx_utc_t *t) {
  if (!m->hist || (uint32_t)(now_ms - m->prev_ms) > GPX_GO_GAP_MS) {
    /* First epoch, or the gate went unevaluated (no fix, rejected fixes) for too long to say what
       the car did meanwhile. A gate that is already true here is not a launch: nothing saw the
       car standing just before it. */
    m->hist = true;
    m->false_ms = 0;
  } else if (!gate) {
    if (!m->prev) {
      m->false_ms += (uint32_t)(now_ms - m->prev_ms);
      if (m->false_ms > GPX_GO_FALSE_CAP_MS) m->false_ms = GPX_GO_FALSE_CAP_MS;
    } else {
      m->false_ms = 0;
    }
  } else {
    if (!m->prev && m->false_ms >= GPX_GO_REST_MS) {
      m->go = true; m->go_t = *t; m->go_ms = now_ms; m->n_go++;
    }
    m->false_ms = 0;
  }
  m->prev = gate;
  m->prev_ms = now_ms;
}

void gpx_marks_sw_start(gpx_marks_t *m, const gpx_utc_t *t) { m->sw0 = true; m->sw0_t = *t; m->n_sw0++; }
void gpx_marks_sw_pause(gpx_marks_t *m, uint32_t elapsed_ms) { m->sw1 = true; m->sw1_ms = elapsed_ms; m->n_sw1++; }

uint8_t gpx_marks_peek(gpx_marks_t *m, gpx_point_t *p, uint32_t now_ms) {
  p->mk = GPX_MK_NONE; p->mk_ms = 0;
  if (m->go && (uint32_t)(now_ms - m->go_ms) > GPX_GO_STALE_MS) { m->go = false; m->n_stale++; }
  if (m->go) { p->mk = GPX_MK_GO; p->mk_t = m->go_t; }
  else if (m->sw0) { p->mk = GPX_MK_SW0; p->mk_t = m->sw0_t; }
  else if (m->sw1) { p->mk = GPX_MK_SW1; p->mk_ms = m->sw1_ms; }
  return p->mk;
}

void gpx_marks_pop(gpx_marks_t *m, uint8_t kind) {
  if (kind == GPX_MK_GO) m->go = false;
  else if (kind == GPX_MK_SW0) m->sw0 = false;
  else if (kind == GPX_MK_SW1) m->sw1 = false;
}
#endif /* ALTURA_GPX_LOGGER || GPX_HOST_TEST */
