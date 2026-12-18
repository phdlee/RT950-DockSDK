/* cec/radio.h - module RADIO: the VHF/UHF/HF receiver (two BK4829), the radio's VFO slots A/B/C, memory channels, radio
   events, state for status screens, raw BK4829 registers. Frequencies are in 10 Hz units (f10). */
#ifndef CEC_RADIO_H
#define CEC_RADIO_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_RADIO  CEC_FOURCC('R', 'A', 'D', ' ')
#define CEC_RADIO_VER  4u

#ifndef CEC_HOST
enum { RX_FM = 0, RX_AM = 1, RX_DSB = 2, RX_CW = 3 };      /* rx_tune demodulator */
enum { PWR_HIGH = 0, PWR_MID = 1, PWR_LOW = 2 };
#endif

typedef struct {
    cec_mod_hdr_t h;
    /* external receiver hold: the app tunes the receiver itself (the VFO receiver is held until rx_off / the app ends) */
    void (*rx_tune)(uint32_t f10, int mode);           /* RX_*; speaker on */
    void (*rx_off)(void);                                               /* give the receiver back to the radio (also done when the app ends) */
    uint16_t (*rx_rssi)(void);                         /* raw, ~2 per dB */
    bool (*rx_allowed)(uint32_t f10);                                   /* f10 is inside the radio's receive ranges */
    bool (*tx_allowed)(uint32_t f10);                  /* the radio's band limits */
    int  (*chip_of)(uint32_t f10);                     /* the receiving BK4829 of f10: 0 = PE8 (VHF 136-200 MHz), 1 = PE15 (UHF and the low band < 64 MHz) - work14: was described the other way round */
    void (*bk_write)(int chip, uint8_t reg, uint16_t v);                /* write a BK4829 register: chip 0 VHF / 1 UHF-low band (chip_of), expert use */
    uint16_t (*bk_read)(int chip, uint8_t reg);                         /* read a BK4829 register */
    /* the radio's slots A, B, C (0..2). Reading is free; writing needs CEC_P_RADIO and follows the menu rules.
       0 ok, -1 invalid, -2 not allowed (band / channel slot), -3 busy (TX), -4 permission missing */
    int  (*vfo_get)(int v, cec_vfo_cfg_t *out);
    int  (*vfo_set)(int v, const cec_vfo_cfg_t *in, uint32_t mask);   /* CEC_VF_* fields */
    int  (*vfo_select)(int v);                                          /* make slot v (0..2) the selected one: same codes as vfo_set */
    /* memory channels: absolute index (zone z, channel c = z * 99 + c). write / delete need CEC_P_CHWRITE */
    int  (*ch_count)(void);
    int  (*ch_read)(int idx, cec_ch_t *out);            /* 0 ok, -1 empty */
    int  (*ch_write)(int idx, const cec_ch_t *in);                      /* write channel idx (CEC_P_CHWRITE): 0 ok, -1 bad name / index, -2 frequency outside the band, -4 permission */
    int  (*ch_delete)(int idx);                                         /* delete channel idx (CEC_P_CHWRITE) */
    int  (*ch_used)(uint16_t *per_zone10);              /* channels in use (per zone optional, 10 entries) */
    void (*zone_label)(int z, char *out13);                             /* name of zone z (0..9), "" = none */
    /* events for the foreground app (queue starts with the first call) */
    bool (*ev_poll)(cec_event_t *e);
    /* state */
    bool (*slot_info)(int v, cec_slot_t *out);
    void (*tx_info)(cec_txinfo_t *out);                                 /* transmit state: keyed, slot, why the last PTT was refused, time-out left */
    void (*scan_info)(cec_scaninfo_t *out);                             /* scan state: scanning, slot, hits, the last hit frequencies */
    void (*vfo_info)(int v, cec_vfo_info_t *out);       /* what the main screen shows of slot v */
    void (*radio_info)(cec_radio_info_t *out);                          /* state of the whole radio: selected / RX / TX slot, squelch, S-meter, lock, battery, GPS clock */
    /* --- version 1 ends here --- */
    /* version 2: the watch list - on the main screen the receiver visits the current slot and these frequencies in turn and stays
       on one while its squelch is open (one receiver: a quick round, not simultaneous). n = 0 ends it. Needs perms "radio". */
    int  (*watch_set)(const cec_watch_t *list, int n);          /* 0 ok, -1 bad, -4 permission */
    void (*watch_state)(cec_watch_state_t *out);                        /* the watch list now: entry heard, squelch, RSSI */
    /* --- version 2 ends here --- */
    /* version 3 (firmware 2026-11-27): the frequency database (disk0 "freq.fdb", the Manager's Frequency DB page): the entry for f10,
       a spot before the narrowest segment holding it. true = found. Free (no permission), a few SPI reads */
    bool (*freq_info)(uint32_t f10, cec_freq_info_t *out);
    /* --- version 3 ends here --- */
    /* version 4 (Dock 2026-12-05, work22): the main screen's band scope. While nothing is received on the main screen, `burst`
       points of the row start_f10 + i * step_f10 (i < npts) are measured: retune, wait settle_us, RSSI (raw / 2 = dBm + 160,
       0 = not measured: another chip / RF path, outside the receive range) into buf[i], then the receiver goes back to the slot
       it listens to. work24: with dual watch, 3 x burst points at each slot change (the change resets the receiver anyway), only
       while the receiver is on the main VFO's band (other bands' points wait); without dual watch every 3rd tick (60 ms), and the
       tick after a burst reads neither squelch nor RSSI - the squelch counts its samples between (both VFOs are heard). Only the frequency moves: the
       slot's filter (DSB / CW: Radio > SSB/CW Filter) stays; the first point after leaving the slot waits twice settle_us. buf: npts bytes of the caller's
       RAM (the active skin or the foreground app), written while it runs. c = 0 or npts = 0 stops it (also when the skin goes).
       0 ok, -1 bad values (npts 1..200, burst 1..8, settle 300..10000 us), -2 buf not the caller's RAM */
    int  (*scope)(const cec_rscope_t *c, uint8_t *buf);
    uint32_t (*scope_seq)(void);                       /* full rows so far x 256 + the next point (0 = off): new data when it changes */
    /* --- version 4 ends here --- */
} cec_radio_t;

#endif
