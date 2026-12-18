/* cec/skin.h - module SKIN: what a skin needs to draw the Dock's screens. A skin (CPK_KIND_SKIN) returns cec_skin_cb_t
   from start(); the Dock calls draw(e) for every part of a screen whose bit is set in cb->screens (e->screen =
   CEC_SCR_MAIN or CEC_SCR_RADIO, e->part = FACE_*). classic(e) draws the Dock's own look of the same part. */
#ifndef CEC_SKIN_H
#define CEC_SKIN_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_SKIN  CEC_FOURCC('S', 'K', 'I', 'N')
#define CEC_SKIN_VER  2u

typedef struct {
    cec_mod_hdr_t h;
    void (*classic)(const cec_face_ev_t *e);           /* the Dock's own drawing of this part */
    int  (*screen)(void);                              /* CEC_SCR_* on display now, -1 = an app */
    void (*vfo)(int v, cec_vfo_info_t *out);                            /* what the main screen shows of slot v: frequencies, name, channel, power, mode, tones, selected */
    void (*vfo_ex)(int v, cec_vfo_ex_t *out);                           /* more of slot v: offset, tones, step, squelch */
    void (*radio)(cec_radio_info_t *out);                               /* the radio's state (selected slot, RX / TX, S-meter, lock, battery, GPS clock) */
    void (*main_ex)(cec_main_ex_t *out);                                /* more main screen state (repeat, DTMF entry, APRS markers) */
    void (*bcast)(cec_bcast_info_t *out);              /* broadcast receiver state */
    uint16_t (*panel_bg)(int v);                                        /* the background colour the Dock uses for the panel of slot v */
    void (*icon)(int id, int y, int x, uint16_t bg);   /* FI_* classic icons */
    /* --- version 1 ends here --- */
    /* an app that draws a Dock screen itself (the radio app of the default skin pack, role RADIO) offers each part to the active
       skin first: true = the skin drew it, false = draw it yourself. screen = CEC_SCR_RADIO ... */
    bool (*part)(int screen, int part, int kind, int level, int full);
    /* --- version 2 ends here --- */
} cec_skin_t;

#endif
