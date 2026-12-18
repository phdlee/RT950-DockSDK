/* cecscan.c - see cecscan.h */
#include <string.h>
#include "cecscan.h"

static uint32_t count_of(const cec_scan_t *s) { return s->list ? s->n : (s->step ? (s->end - s->start) / s->step + 1u : 1u); }
uint32_t cec_scan_count(const cec_scan_t *s) { return count_of(s); }
static uint32_t freq_at(const cec_scan_t *s, int32_t i) { return s->list ? s->list[i].f10 : s->start + (uint32_t)i * s->step; }
static int is_locked(const cec_scan_t *s, uint32_t f) { for (int i = 0; i < s->nlocked; i++) if (s->locked[i] == f) return 1; return 0; }
static int skipped(const cec_scan_t *s, int32_t i) { return (s->list && (s->list[i].flags & CEC_SCAN_SKIP)) || is_locked(s, freq_at(s, i)); }
static int is_prio(const cec_scan_t *s, int32_t i) { return s->list && (s->list[i].flags & CEC_SCAN_PRIORITY) && !skipped(s, i); }

static void defaults(cec_scan_t *s, const cec_scan_cfg_t *cfg)
{
    static const cec_scan_cfg_t D = CEC_SCAN_CFG_DEFAULT;
    s->cfg = cfg ? *cfg : D;
    if (!s->cfg.max_lock || s->cfg.max_lock > 16) s->cfg.max_lock = 16;
    s->dir = 1; s->fresh = 1; s->state = CEC_SCAN_SCANNING;
}
void cec_scan_init_list(cec_scan_t *s, const cec_scan_ch_t *list, int n, const cec_scan_cfg_t *cfg)
{
    memset(s, 0, sizeof *s); s->list = list; s->n = (uint16_t)n; defaults(s, cfg);
    s->cur = n ? list[0].f10 : 0;
}
void cec_scan_init_range(cec_scan_t *s, uint32_t a, uint32_t b, uint32_t step, const cec_scan_cfg_t *cfg)
{
    memset(s, 0, sizeof *s); s->start = a <= b ? a : b; s->end = a <= b ? b : a; s->step = step ? step : 1; defaults(s, cfg); s->cur = s->start;
}

/* move `pos` to the next scannable entry in the direction; returns 1 when it wrapped around, -1 when nothing is scannable */
static int advance(cec_scan_t *s)
{
    int32_t n = (int32_t)count_of(s), p = s->pos;
    int wrapped = 0;
    for (int32_t k = 0; k < n; k++) {
        p += s->dir;
        if (p >= n) { p = 0; wrapped = 1; } else if (p < 0) { p = n - 1; wrapped = 1; }
        if (!skipped(s, p)) { s->pos = p; return wrapped; }
    }
    return -1;
}

static void tune_to(cec_scan_t *s, uint32_t now) { s->cur = freq_at(s, s->in_prio ? s->prio_pos : s->pos); s->t_tune = now; s->settling = 1; }

static int next_prio(const cec_scan_t *s, int from)           /* first priority entry at index >= from, -1 */
{
    for (int i = from; i < (int)s->n; i++) if (is_prio(s, i)) return i;
    return -1;
}

int cec_scan_tick(cec_scan_t *s, uint32_t now, int sq)
{
    int ev = 0;
    if (s->state == CEC_SCAN_PAUSED || count_of(s) == 0) return 0;
    if (s->fresh) {                                                     /* first tune / after skip, step, resume */
        s->fresh = 0;
        if (s->state == CEC_SCAN_HOLDING) s->state = CEC_SCAN_SCANNING;
        if (!s->in_prio && skipped(s, s->pos)) { if (advance(s) < 0) return 0; }          /* the start entry is locked out */
        tune_to(s, now); if (!s->t_prio) s->t_prio = now;
        return CEC_SCAN_RETUNE;
    }
    if (s->state == CEC_SCAN_HOLDING) {
        if (s->cfg.prio_interval_ms && s->list && !s->in_prio && (uint32_t)(now - s->t_prio) >= s->cfg.prio_interval_ms) {      /* look at the priority entries while listening */
            int np = next_prio(s, 0);
            if (np >= 0) { s->in_prio = 1; s->was_hold_prio = 1; s->saved_pos = s->pos; s->prio_pos = (int16_t)np; s->state = CEC_SCAN_SCANNING; tune_to(s, now); return CEC_SCAN_RETUNE; }
            s->t_prio = now;
        }
        if (sq) s->t_sq = now;
        int go = s->force_go; s->force_go = 0;
        if (s->cfg.resume == CEC_SCAN_RESUME_CARRIER) go |= !sq && (uint32_t)(now - s->t_sq) >= s->cfg.hang_ms;
        else if (s->cfg.resume == CEC_SCAN_RESUME_TIME) go |= (uint32_t)(now - s->t_hold) >= s->cfg.dwell_ms;
        if (!go) return 0;
        s->state = CEC_SCAN_SCANNING; ev |= CEC_SCAN_RESUMED;
        s->t_prio = now;
        if (s->in_prio) { s->in_prio = 0; s->pos = s->saved_pos; }       /* the priority stop is over: back to the normal walk (go on after the entry we left) */
        int w = advance(s); if (w < 0) return ev; if (w > 0) ev |= CEC_SCAN_WRAPPED;
        tune_to(s, now);
        return ev | CEC_SCAN_RETUNE;
    }
    if (s->settling) {
        if ((uint32_t)(now - s->t_tune) < s->cfg.settle_ms) return 0;
        s->settling = 0;
        if (sq) {
            s->state = CEC_SCAN_HOLDING; s->t_sq = now;
            if (s->was_hold_prio && !s->in_prio) { s->was_hold_prio = 0; return 0; }      /* back on the entry we were listening to: no new hit */
            s->was_hold_prio = 0; s->t_hold = now; s->hits++;
            return CEC_SCAN_HIT;
        }
        if (s->was_hold_prio && !s->in_prio) s->was_hold_prio = 0;                     /* the signal we left is gone: scan on */
        if (s->in_prio) {                                               /* no signal on this priority entry: the next one, or back */
            int np = next_prio(s, s->prio_pos + 1);
            if (np >= 0) { s->prio_pos = (int16_t)np; tune_to(s, now); return CEC_SCAN_RETUNE; }
            s->in_prio = 0; s->pos = s->saved_pos; s->t_prio = now;
            tune_to(s, now); return CEC_SCAN_RETUNE;                    /* return to the entry we left (retune, settle again) */
        }
    }
    /* scanning, no signal on the current entry (or the settle just ended without one): time for a priority visit, else the next entry */
    if (s->cfg.prio_interval_ms && s->list && !s->in_prio && (uint32_t)(now - s->t_prio) >= s->cfg.prio_interval_ms) {
        int np = next_prio(s, 0);
        if (np >= 0) { s->in_prio = 1; s->saved_pos = s->pos; s->prio_pos = (int16_t)np; tune_to(s, now); return CEC_SCAN_RETUNE; }
        s->t_prio = now;
    }
    if (!s->settling) {
        int w = advance(s);
        if (w < 0) return 0;
        if (w > 0) ev |= CEC_SCAN_WRAPPED;
        tune_to(s, now);
        ev |= CEC_SCAN_RETUNE;
    }
    return ev;
}

void cec_scan_pause(cec_scan_t *s) { s->state = CEC_SCAN_PAUSED; }
void cec_scan_resume(cec_scan_t *s, uint32_t now)
{
    if (s->state == CEC_SCAN_PAUSED) { s->state = CEC_SCAN_SCANNING; s->fresh = 1; (void)now; return; }
    if (s->state == CEC_SCAN_HOLDING) s->force_go = 1;                    /* leave the hold now: the next tick goes on */
}
void cec_scan_skip(cec_scan_t *s)
{
    if (s->nlocked < s->cfg.max_lock) s->locked[s->nlocked++] = s->cur;
    s->state = CEC_SCAN_SCANNING; s->settling = 0; s->in_prio = 0;
    int w = advance(s); (void)w;
    s->fresh = 1;
}
void cec_scan_step(cec_scan_t *s, int dir)
{
    int d = s->dir; s->dir = (int8_t)(dir < 0 ? -1 : 1);
    s->state = CEC_SCAN_SCANNING; s->settling = 0; s->in_prio = 0;
    advance(s); s->dir = (int8_t)d; s->fresh = 1;
}
void cec_scan_set_dir(cec_scan_t *s, int dir) { s->dir = (int8_t)(dir < 0 ? -1 : 1); }
void cec_scan_clear_locks(cec_scan_t *s) { s->nlocked = 0; }
