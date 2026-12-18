/* cec/sweep.h - module SWEEP: RSSI sweep over up to 256 points (band scope, spectrum apps). Holds the receiver like
   radio->rx_tune; do not mix them. */
#ifndef CEC_SWEEP_H
#define CEC_SWEEP_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_SWEEP  CEC_FOURCC('S', 'W', 'E', 'P')
#define CEC_SWEEP_VER  1u

typedef struct {
    cec_mod_hdr_t h;
    int  (*start)(const cec_sweep_t *cfg);             /* 0 ok, -1 bad, -2 outside the receive limits, -3 transmitting */
    int  (*poll)(uint8_t *rssi, int *done);            /* ~5 ms per call: 1 = pass complete, 0 = going on, -1 = no sweep */
    void (*stop)(void);                                                 /* stop the sweep (Dock 2026-12-04+: the receiver stays held - radio->rx_off gives it back, the app end does; the speaker is on again for the next rx_tune) */
    /* --- version 1 ends here --- */
} cec_sweep_mod_t;

#endif
