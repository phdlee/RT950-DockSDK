/* cec/fentry.h - the common frequency entry of every app (work20), header only: feed it the keys, it keeps the digits, draws
   nothing (cec_fe_text gives the text to show) and hands back the frequency in 10 Hz units.

   The rule, the same in every program (and on the Dock's main screen):
     digits          the MHz part; after 3 MHz digits the point comes by itself (1 4 5 5 0 0 = 145.500 MHz)
     *               the MHz part ends here: 2 1 * 5 = 21.5.. MHz, 7 * 0 7 4 = 7.074 MHz (also after 4 digits: 1 2 9 6 * = 1296 MHz)
     then            kHz digits (3), then 10 Hz digits (2); the 5th one ends the entry
     #  or  MENU     the entry ends, the digits not typed are zeros (1 4 5 # = 145.000 MHz, 2 1 * 5 # = 21.500 MHz)
     EXIT            drops the entry
   Usage:
     static cec_fentry_t FE;
     key(): if (cec_fe_active(&FE)) { uint32_t f; int r = cec_fe_key(&FE, k, &f);
                                      if (r == CEC_FE_DONE) tune(f); if (r != CEC_FE_NONE) { draw(); return; } }
            else { int d = keys->digit(k); if (d >= 0) { cec_fe_begin(&FE, d); draw(); return; } }
     draw(): char t[16]; cec_fe_text(&FE, t, sizeof t);   ->  "145.5--"  "21.5--"  "7.07-" */
#ifndef CEC_FENTRY_H
#define CEC_FENTRY_H

typedef struct {
    char mhz[5]; uint8_t nm;           /* MHz digits typed (1..4) */
    char frac[6]; uint8_t nf;          /* digits after the point: kHz (3) then 10 Hz (2) */
    uint8_t point, on;                 /* the point is set; an entry is open */
    uint32_t t_ms;                     /* last key (an app may drop the entry after a pause) */
} cec_fentry_t;

enum { CEC_FE_NONE = 0,               /* the key is not the entry's: the app does its job */
       CEC_FE_EDIT,                   /* a digit / the point: redraw the entry */
       CEC_FE_DONE,                   /* the entry is complete: *f10 is the frequency (10 Hz units) */
       CEC_FE_CANCEL };               /* EXIT: the entry is gone */

static inline bool cec_fe_active(const cec_fentry_t *e) { return e->on != 0; }
static inline void cec_fe_cancel(cec_fentry_t *e) { e->on = 0; e->nm = e->nf = e->point = 0; }

/* the frequency of what is typed (missing digits = 0), 10 Hz units */
static inline uint32_t cec_fe_value(const cec_fentry_t *e)
{
    uint32_t mhz = 0, fr = 0;
    for (int i = 0; i < e->nm; i++) mhz = mhz * 10u + (uint32_t)(e->mhz[i] - '0');
    for (int i = 0; i < 5; i++) fr = fr * 10u + (uint32_t)(i < e->nf ? e->frac[i] - '0' : 0);
    return mhz * 100000u + fr;                       /* 1 MHz = 100000 x 10 Hz; frac: 5 digits = 10 Hz steps */
}

/* the first digit opens the entry */
static inline void cec_fe_begin(cec_fentry_t *e, int digit)
{
    cec_fe_cancel(e);
    e->on = 1; e->mhz[0] = (char)('0' + digit); e->nm = 1;
    e->t_ms = dk ? dk->millis() : 0;
}

/* a key; *f10 is set on CEC_FE_DONE */
static inline int cec_fe_key(cec_fentry_t *e, uint8_t k, uint32_t *f10)
{
    if (!e->on) return CEC_FE_NONE;
    e->t_ms = dk ? dk->millis() : 0;
    int d = keys ? keys->digit(k) : -1;
    if (d >= 0) {
        if (!e->point) {
            e->mhz[e->nm++] = (char)('0' + d);
            if (e->nm == 3) e->point = 1;              /* 3 MHz digits: the point comes by itself */
            return CEC_FE_EDIT;
        }
        if (e->nf < 5) e->frac[e->nf++] = (char)('0' + d);
        if (e->nf < 5) return CEC_FE_EDIT;
        if (f10) *f10 = cec_fe_value(e);
        cec_fe_cancel(e); return CEC_FE_DONE;
    }
    if (k == K_STAR) {                                 /* the MHz part ends here (also after 4 digits: 1296*) */
        if (!e->point) e->point = 1;
        else if (e->nm == 3 && e->nf == 1) { e->mhz[3] = e->frac[0]; e->nm = 4; e->nf = 0; }   /* 1 2 9 6 *: the 4th digit was MHz */
        return CEC_FE_EDIT;
    }
    if (k == K_HASH || k == K_MENU) {                  /* done: the rest zeros */
        if (f10) *f10 = cec_fe_value(e);
        cec_fe_cancel(e); return CEC_FE_DONE;
    }
    if (k == K_EXIT) { cec_fe_cancel(e); return CEC_FE_CANCEL; }
    return CEC_FE_NONE;
}

/* the text to show: "145.5--" (the places not typed as -, in every frequency font; the 10 Hz places only when typed) */
static inline void cec_fe_text(const cec_fentry_t *e, char *out, int n)
{
    int k = 0;
    for (int i = 0; i < e->nm && k < n - 1; i++) out[k++] = e->mhz[i];
    if (!e->point && k < n - 1) out[k++] = '-';
    if (k < n - 1) out[k++] = '.';
    int show = e->nf > 3 ? 5 : 3;
    for (int i = 0; i < show && k < n - 1; i++) out[k++] = i < e->nf ? e->frac[i] : '-';
    out[k] = 0;
}

#endif
