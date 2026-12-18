/* cec/tx.h - module TX: everything that transmits. Needs CEC_P_TX. The Dock keys the transmitter (band limits, power,
   time-out); an app never drives the PA itself. */
#ifndef CEC_TX_H
#define CEC_TX_H
#include "../cec_dock.h"

#define CEC_MOD_TX  CEC_FOURCC('T', 'X', ' ', ' ')
#define CEC_TX_VER  5u

enum { CEC_CWK_ON = 1, CEC_CWK_PTT = 2 };   /* cw_keyer flags */
enum { CEC_MIC_HIFI = 1, CEC_MIC_NOPRE = 2,    /* mic_begin flags: the TX audio band filters off (300 Hz high pass, 3 kHz low
                                                  pass: the full microphone band), no pre-emphasis */
       CEC_MIC_LOW = 4 };                      /* TX v5 (Dock 1.7): low power, at most 500 mW - the TX band limits do not apply (any
                                                  frequency of the receive range, never the air band); the power step is low and
                                                  carrier_level is capped at the drive of 500 mW (VHF 245, UHF 205) */
#define CEC_MIC_GAIN(n)  ((uint8_t)(((n) & 15) << 4))   /* mic_begin flags bits 4..7: microphone gain 1..15 (BK4829 REG_7D = n x 2 + 1);
                                                           0 = the radio's Mic Gain setting */
typedef struct {
    uint8_t on, key, tx, sending;            /* keyer running, key down now, transmitter up, text being sent */
    uint8_t wpm, ready, fcw, pad;            /* speed, TX Ready (0 off, 1 Instant, 2 Arm 1st: the first touch only keys the TX - work15), the slot is FCW (tone on FM) */
    uint16_t tone, pad2;                     /* CW tone Hz */
    char sent[32];                           /* the last characters sent (text and the paddles decoded) */
} cec_cw_state_t;                            /* 44 bytes */

typedef struct {
    cec_mod_hdr_t h;
    /* FM transmission of DAC audio the app produces with audio->out_start (8..48 kHz, 12 bit, mid 0x800) */
    bool (*audio_begin)(uint32_t f10, uint8_t power, uint16_t max_seconds);   /* max 0 = 60, cap 300 */
    void (*audio_end)(void);                                            /* unkey (also at the time-out, PTT, EXIT or the end of the app) */
    bool (*audio_on)(void);                            /* false after the time-out / a PTT or EXIT stop */
    /* carrier (CW / custom keying): level 0..255 is the PA drive (ISR safe) */
    bool (*carrier_begin)(uint32_t f10, uint8_t power);
    void (*carrier_level)(uint8_t lvl);                                 /* PA drive 0..255 while the carrier is up (interrupt safe: a CW keyer may call it from a timer) */
    void (*carrier_end)(void);                                          /* carrier off */
    /* DTMF digits "0-9 A-D * #" (up to 32) on the selected slot; on/off 0 = the radio's settings.
       0 started, -1 bad digits, -2 not allowed, -3 busy, -4 permission */
    int  (*dtmf_send)(const char *digits, uint16_t on_ms, uint16_t off_ms);
    bool (*dtmf_busy)(void);                                            /* digits are still being sent */
    void (*dtmf_abort)(void);                                           /* stop sending digits now */
    /* --- version 1 ends here --- */
    /* version 2 (Dock 2026-11-30+): the Dock's own CW keyer for the app - the paddles of the CW settings (side keys / the jack),
       iambic, speed, tone, CW Delay, TX Ready, the side tone - transmitting on the SELECTED slot: CW (carrier) or FCW (the tone
       on FM) by its mode (set the slot to CW / FCW with radio->vfo_set first), its TX frequency and power. The keyer sends in a
       1 ms interrupt and the Dock runs StandAlone while it transmits. */
    int  (*cw_keyer)(int flags);              /* CEC_CWK_ON (| CEC_CWK_PTT: PTT is a straight key, else PTT is the app's key); 0 = off.
                                                 0 ok, -1 the selected slot is not CW / FCW, -4 permission. Off at the app's end */
    bool (*cw_send)(const char *text);        /* queue text (A-Z 0-9 / ? . , = space, 63 max); false = keyer off or still sending */
    void (*cw_abort)(void);                   /* stop the text now */
    void (*cw_state)(cec_cw_state_t *out);                  /* v2: the keyer: on the air, sending, the last characters sent, WPM, tone */
    void (*cw_set)(int wpm, int tone);        /* change the radio's CW speed (5..40) / tone (400..1000 Hz); other values keep it; saved */
    /* --- version 2 ends here --- */
    /* version 3 (Dock 2026-12-06, work24): voice - the microphone on the air on the SELECTED slot, as the radio's own PTT (its TX
       frequency / offset, tones, power, time-out, PTT ID, roger). An app gets PTT as a key (K_PTT): call voice(true) at EV_PRESS
       and voice(false) at EV_RELEASE. true = on the air; false = refused (TX band limits, receive only, busy lockout, another
       transmission, permission). It also ends at the app's end. */
    bool (*voice)(bool on);
    /* --- version 3 ends here --- */
    /* version 4 (Dock 1.6, work37): the microphone as a wide FM transmitter on any allowed frequency (wireless microphone, guide /
       translation systems): the carrier of carrier_begin, modulated by the microphone. power: step 0 high / 1 mid / 2 low; then
       carrier_level(1..255) sets the PA drive (the share of the calibrated APC: the output for "100 mW" .. "10 W" is the app's
       table). dev: the BK4829 deviation REG_40 bits 0..11 (0x50A = the radio's own FM voice deviation; 0xFFF the chip's
       widest). The radio's TX band limits apply; no time-out (the app ends it). 0 ok, -1 not allowed here (TX band limits),
       -2 busy (another transmission), -4 permission. carrier_end / the app's end stop it and restore the BK4829 audio set. */
    int  (*mic_begin)(uint32_t f10, uint8_t power, uint16_t dev, uint8_t flags);   /* CEC_MIC_* flags */
    void (*mic_set)(uint16_t dev, uint8_t flags);                       /* change the deviation / flags while on the air */
    /* --- version 4 ends here --- */
    /* version 5 (Dock 1.7, work38): no new member - mic_begin takes CEC_MIC_LOW (<= 500 mW without the TX band limits) */
} cec_tx_t;

#endif
