/* cec/bcast.h - module BCAST: the Si4732 broadcast receiver (FM / AM LW MW SW / SSB / CW), the stock option block and
   the shortwave station list. Needs CEC_P_BCAST. */
#ifndef CEC_BCAST_H
#define CEC_BCAST_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_BCAST  CEC_FOURCC('B', 'C', 'S', 'T')
#define CEC_BCAST_VER  4u                 /* 4: audio(-1) keeps the Si4732 powered (no new members) */

#ifndef CEC_HOST
enum { SI_FM = 0, SI_AM = 1, SI_LSB = 2, SI_USB = 3, SI_CW = 4 };
#endif

typedef struct {
    cec_mod_hdr_t h;
    void (*power_up)(int mode, uint8_t ssb_bw);       /* SI_*; without the SSB patch SSB/CW come up as AM (ssb_ready) */
    /* receive on the Si4732, send on the BK4829 (CEC Digital, 1 - 30 MHz): the Dock takes the Si4732 off the antenna (its RF path to
       normal) for every BK4829 transmission and back after it (Dock 2026-11-30+); mute the audio yourself meanwhile (RX_HARD_MUTE) */
    void (*power_down)(void);                                           /* Si4732 off, the speaker path back to the BK4829 */
    void (*tune)(int mode, uint16_t f, bool usb);     /* FM 10 kHz units, AM / SSB kHz */
    void (*volume)(uint8_t v);                        /* 0..63 */
    void (*mute)(bool m);                                               /* audio mute on / off */
    void (*bfo)(int16_t hz);                                            /* SSB / CW beat frequency offset in Hz, NEGATIVE = receives higher: use cec/ssbdial.h for a dial */
    bool (*rsq)(int mode, uint8_t *rssi, uint8_t *snr, bool *stereo, bool *valid); /* signal quality: RSSI dBuV, SNR dB, FM stereo, valid (a station); false = no answer */
    void (*set_prop)(uint16_t prop, uint16_t v);                        /* set a Si4732 property (Silicon Labs AN332) */
    /* work25 (Dock 2026-12-06): while the Si4732 audio is on, the BK4829 VFO receiver is shut (its squelch never opens, its audio
       stays muted - it joined the Si4732 in the speaker and in the decoders' audio); audio(-1), power_down and the app's end
       open it again. radio->rx_tune (the app's own BK4829 receiver) is not affected. */
    void (*audio)(int mode);                          /* route the Si4732 audio to the speaker; -1 (version 4) = back to the BK4829
                                                         with the Si4732 kept powered and muted (no new SSB patch load later: audio(SI_*)
                                                         + mute(false) to come back) */
    void (*cmd)(const uint8_t *b, int n);             /* raw command / reply */
    void (*read)(uint8_t *b, int n);                                    /* read n reply bytes after cmd() */
    bool (*ssb_ready)(void);                          /* the SSB patch is in the SPI flash (Manager upload) */
    uint8_t *(*b000)(void);                           /* the stock 0x99 byte receiver option block (edit in place) */
    void (*b000_save)(void);                                            /* store the option block (b000) in the SPI flash */
    bool (*sw_station)(uint16_t khz, cec_sw_info_t *out);   /* SW list entry for an AM frequency */
    /* for skins: the receiver state a radio app publishes (the Dock's own radio screen publishes it too) */
    void (*info_set)(const cec_bcast_info_t *info);
    void (*info_get)(cec_bcast_info_t *out);                            /* read the receiver state (what a skin shows) */
    /* --- version 1 ends here --- */
    /* version 2 (firmware 2026-11-28): the whole shortwave list, sorted by kHz (swlist.db, DATA_FILES.md) */
    int  (*sw_count)(void);                                             /* stations in the list */
    bool (*sw_get)(int i, cec_sw_rec_t *out);                           /* station i (0 .. sw_count - 1), on_air from the radio's UTC clock */
    int  (*sw_lower)(uint16_t khz);                                     /* index of the first station at or above khz (sw_count = none) */
    int  (*utc_hhmm)(int *wday);                                        /* UTC hhmm from GPS (-1 = no time), weekday 0 = Monday (-1 unknown) */
    /* --- version 2 ends here --- */
    /* version 3: the FM broadcast list (fmlist.db), sorted by frequency */
    int  (*fm_count)(void);
    bool (*fm_get)(int i, cec_fm_rec_t *out);                         /* station i (0 .. fm_count() - 1); false = no such record */
    /* --- version 3 ends here --- */
} cec_bcast_t;

#endif
