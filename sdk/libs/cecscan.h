/*
 * cecscan.h - scan engine for CEC apps: walks a list of frequencies or a range, listens on each, stops on a signal and goes on by a resume rule. Pure logic (no radio calls):
 * you feed it the time and the squelch state, it tells you when to tune and what to tune. Open source SDK, C99, no heap, written from the usual behaviour of
 * scanners (own design). Use it with api->rx_tune / api->rx_rssi, or with vfo_set (API 9), or with anything else that can tune.
 *
 *   cec_scan_t s;  cec_scan_init_range(&s, 14500000, 14600000, 1250, &cfg);          // 145.000 - 146.000 MHz in 12.5 kHz steps (10 Hz units)
 *   loop (every ~5 ms):  int ev = cec_scan_tick(&s, now_ms, squelch_open);
 *                        if (ev & CEC_SCAN_RETUNE) tune(cec_scan_freq(&s));          // never tune anywhere else: the engine waits for the settle time after this
 *                        if (ev & CEC_SCAN_HIT)    show(cec_scan_freq(&s));          // stopped on a signal
 *
 * Rules implemented: settle time after every tune; a signal must be present when the settle time ends; resume after the carrier is gone for `hang_ms` (carrier), after
 * `dwell_ms` (time), or never until cec_scan_resume() (hold); lockout of frequencies for this scan (cec_scan_skip) and per-entry skip flags; priority entries that are
 * visited every `prio_interval_ms`; direction up / down, wrap-around, pause, manual step.
 */
#ifndef CECSCAN_H
#define CECSCAN_H
#include <stdint.h>
#include <stddef.h>

enum { CEC_SCAN_SKIP = 1, CEC_SCAN_PRIORITY = 2 };                     /* cec_scan_ch_t.flags */
typedef struct { uint32_t f10; uint8_t flags; } cec_scan_ch_t;

enum { CEC_SCAN_RESUME_CARRIER = 0, CEC_SCAN_RESUME_TIME = 1, CEC_SCAN_RESUME_HOLD = 2 };
typedef struct {
    uint16_t settle_ms;                 /* wait after a tune before the squelch is read (BK4829: 20 - 40) */
    uint8_t  resume;                    /* CEC_SCAN_RESUME_* */
    uint16_t hang_ms;                   /* carrier rule: go on this long after the signal is gone */
    uint16_t dwell_ms;                  /* time rule: go on this long after the stop, signal or not */
    uint16_t prio_interval_ms;          /* 0 = no priority checks; else visit the priority entries every this long (not while holding on one) */
    uint8_t  max_lock;                  /* 0 = 16: how many frequencies cec_scan_skip may lock out (max 16) */
} cec_scan_cfg_t;
#define CEC_SCAN_CFG_DEFAULT { 30, CEC_SCAN_RESUME_CARRIER, 2000, 5000, 0, 16 }

enum { CEC_SCAN_RETUNE = 1, CEC_SCAN_HIT = 2, CEC_SCAN_RESUMED = 4, CEC_SCAN_WRAPPED = 8 };    /* cec_scan_tick result bits */
enum { CEC_SCAN_SCANNING = 0, CEC_SCAN_HOLDING = 1, CEC_SCAN_PAUSED = 2 };

typedef struct {
    /* what is scanned */
    const cec_scan_ch_t *list; uint16_t n;          /* list mode (list != NULL) */
    uint32_t start, end, step;                      /* range mode */
    cec_scan_cfg_t cfg;
    /* state (read-only for you) */
    int32_t  pos;                                   /* current position (list index / range step) */
    int8_t   dir;                                   /* +1 up, -1 down */
    uint8_t  state;                                 /* CEC_SCAN_* */
    uint8_t  settling, in_prio, was_hold_prio;          /* was_hold_prio: a priority visit started while holding */
    int32_t  saved_pos;                             /* where to go on after a priority visit */
    int16_t  prio_pos;                              /* position inside the priority visit */
    uint32_t t_tune, t_hold, t_sq, t_prio;
    uint32_t locked[16]; uint8_t nlocked;
    uint32_t hits;                                  /* signals found since init */
    uint32_t cur;                                   /* the frequency now tuned (10 Hz) */
    uint8_t  fresh;                                 /* the next tick must retune (after init / skip / step) */
    uint8_t  force_go;                              /* cec_scan_resume() while holding */
} cec_scan_t;

void cec_scan_init_list(cec_scan_t *s, const cec_scan_ch_t *list, int n, const cec_scan_cfg_t *cfg);
void cec_scan_init_range(cec_scan_t *s, uint32_t start_f10, uint32_t end_f10, uint32_t step_f10, const cec_scan_cfg_t *cfg);
int  cec_scan_tick(cec_scan_t *s, uint32_t now_ms, int squelch_open);       /* returns CEC_SCAN_* bits */
static inline uint32_t cec_scan_freq(const cec_scan_t *s) { return s->cur; }
void cec_scan_pause(cec_scan_t *s);                                          /* stay where you are, do nothing until resume */
void cec_scan_resume(cec_scan_t *s, uint32_t now_ms);                        /* from pause or hold: go on (the next tick retunes) */
void cec_scan_skip(cec_scan_t *s);                                           /* lock out the current frequency for this scan and go on */
void cec_scan_step(cec_scan_t *s, int dir);                                  /* manual: go to the next (+1) / previous (-1) entry now */
void cec_scan_set_dir(cec_scan_t *s, int dir);
void cec_scan_clear_locks(cec_scan_t *s);
uint32_t cec_scan_count(const cec_scan_t *s);                                /* entries / steps in the scan */
#endif
