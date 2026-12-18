/* cec/rfdec.h - module RFDEC: the radio's signal decoders as a Dock service (work16, Dock 2026-12-02+; the app RF Hack). The
   receiver audio (9600 Hz behind the radio's audio filter) is processed in the audio interrupt, block by block - nothing is lost
   while the app draws. Messages are kept as text in the app's memory (the newest first).

   What the receiver audio can carry, and so what is here:
     POCSAG 512 / 1200 / 2400 (pagers; FM; baud and polarity found by themselves; BCH corrected; numeric and alphanumeric)
     ACARS (aircraft data link; AM, 131.550 / 131.725 MHz ...; MSK 2400)
     EAS / SAME (NOAA weather radio alerts; FM 162.400 .. 162.550 MHz; AFSK 520.83 baud)
     DTMF, Selcall 5-tone (ZVEI, CCIR / EEA, EIA), CTCSS / DCS (measured by the BK4829 itself)
     OOK / ASK analyzer (AM: remote controls, sensors - pulse widths, PWM / PPM / Manchester guesses, the bits in hex / ASCII)
     FSK analyzer (FM: an unknown NRZ data signal - the baud rate, NRZ / inverted / UART 8N1 / Manchester guesses)
   Not possible with this receiver (an audio path of ~3 kHz sampled at 9.6 kHz): AIS (9600 GMSK), radiosondes RS41 (4800 GFSK)
   / M10 (9600), most TPMS (~19 kbaud), FLEX 3200 / 6400. AX.25 1200 (APRS / satellites) is module TLM, CW / RTTY module HFDEC.
   One audio decoder at a time (decode, hfdec, dv, tlm, rfdec). */
#ifndef CEC_RFDEC_H
#define CEC_RFDEC_H
#include "../cec_dock.h"

#define CEC_MOD_RFDEC CEC_FOURCC('R', 'F', 'D', 'C')
#define CEC_RFDEC_VER 1u

enum { CEC_RF_POCSAG = 0, CEC_RF_ACARS, CEC_RF_EAS, CEC_RF_DTMF, CEC_RF_SELCALL, CEC_RF_SUBTONE, CEC_RF_OOK, CEC_RF_FSK, CEC_RF_N };
enum { CEC_RFM_DATA = 0, CEC_RFM_GUESS = 1, CEC_RFM_INFO = 2 };   /* a decoded message, an analyzer's guess, a note (sync, tone) */

typedef struct {
    uint8_t mode, running, sync, sig;  /* CEC_RF_*, on, locked on a signal now, audio level 0..100 */
    int8_t level_db; uint8_t pad;      /* audio dBFS */
    uint16_t baud;                     /* POCSAG / FSK / OOK: the rate found (0 none) */
    uint32_t msgs, bits, errors;       /* messages, bits or tones seen, corrected / bad code words */
    char info[24];                     /* what it hears now: "POCSAG 1200", "CTCSS 88.5", "1046 Hz", "PWM 380/1140 us" */
} cec_rf_state_t;

typedef struct {
    uint32_t t_ms;                     /* ms since start */
    uint8_t kind, mode;                /* CEC_RFM_*, CEC_RF_* */
    uint16_t len;
    char text[156];                    /* one or more lines ('\n') */
} cec_rf_msg_t;                        /* 164 bytes */

typedef struct {
    cec_mod_hdr_t h;
    uint32_t (*mem_bytes)(int mode, int msgs);           /* app memory for `msgs` kept messages (8 aligned buffer) */
    /* 0 ok, -1 bad mode, -2 memory (too small / not the app's), -3 busy (another audio decoder runs).
       param: POCSAG 0 auto / 512 / 1200 / 2400; FSK 0 auto or the baud; the others 0 */
    int  (*start)(int mode, uint8_t *mem, uint32_t len, int param);
    void (*stop)(void);                                   /* end it and give the app's memory back (also done when the app ends) */
    void (*state)(cec_rf_state_t *out);                    /* what it is doing now: copied into *out */
    int  (*count)(void);                                 /* messages kept */
    bool (*msg)(int i, cec_rf_msg_t *out);               /* i = 0 the newest */
    /* the live stream for the display: the last bits / tones / pulses as text ("10110 0111", "1 2 3", "^380 _1140 ^390") */
    int  (*stream)(char *out, int max);
    int  (*wave)(int8_t *out, int n);                    /* the last n audio samples (n <= 256, 2400 Hz), -128..127; returns n */
    /* --- version 1 ends here --- */
} cec_rfdec_t;

#endif
