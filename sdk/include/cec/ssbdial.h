/* cec/ssbdial.h - SSB / CW dial of the Si4732 without clicks (header only, for apps that use module BCAST).
   Every SSB tune command clicks in the audio. The chip's BFO (property 0x0100, 1 Hz steps) moves the received frequency silently, so the
   dial moves with the BFO within +-14 kHz of the tuned kHz and the chip is tuned again only beyond that.
   The sign: a NEGATIVE BFO receives HIGHER (checked on a radio 2026-12-18). Never send hz % 1000 as it is: the receiver is then off by
   twice that. Use this file instead of bcast->tune + bcast->bfo for SI_LSB / SI_USB.
     static uint16_t si_base;                         // 0 after every power_up, and after any other bcast->tune
     if (!cec_ssb_near(si_base, hz, false)) mute...   // optional: it will click
     cec_ssb_dial(bcast, &si_base, hz, false);        // hz = the carrier (dial) frequency, lsb = false for USB / CW */
#ifndef CEC_SSBDIAL_H
#define CEC_SSBDIAL_H
#include "bcast.h"

/* property 0x0101 (SSB_MODE) for a filter code 0..5 = 1.2 / 2.2 / 3 / 4 / 0.5 / 1.0 kHz: AVC on, AFC off; the sideband cutoff is
   the band-pass one (bit 4 = 0: also cuts above 2 kHz) for the narrow filters, the low-pass one (1) for 2.2 kHz and wider */
static inline uint16_t cec_ssb_mode(int code) { return (uint16_t)((code & 15) | (code >= 1 && code <= 3 ? 1u << 4 : 0u) | (1u << 12) | (1u << 15)); }

#define CEC_SSB_WIN 14000                 /* Hz either side of the tuned kHz (the chip takes +-16383) */

/* *base: the tuned kHz, + 0x8000 = tuned as LSB, 0 = unknown. true = hz is reached with the BFO alone (no click) */
static inline bool cec_ssb_near(uint16_t base, uint32_t hz, bool lsb)
{
    int32_t o = (int32_t)hz - (int32_t)(base & 0x7FFFu) * 1000;
    return base && (base >> 15) == (lsb ? 1u : 0u) && o >= -CEC_SSB_WIN && o <= CEC_SSB_WIN;
}
/* go to hz; returns the distance from the tuned kHz in Hz (what the BFO does now) */
static inline int16_t cec_ssb_dial(const cec_bcast_t *bc, uint16_t *base, uint32_t hz, bool lsb)
{
    if (!cec_ssb_near(*base, hz, lsb)) {
        uint16_t k = (uint16_t)((hz + 500u) / 1000u);
        *base = (uint16_t)(k | (lsb ? 0x8000u : 0u));
        /* SSB_TUNE_FREQ; the antenna capacitor: automatic on LW / MW, 1 on short wave (bcast->tune always sends 1) */
        uint8_t c[6] = { 0x40, (uint8_t)(lsb ? 0x40 : 0x80), (uint8_t)(k >> 8), (uint8_t)k, 0, (uint8_t)(k < 1800u ? 0 : 1) };
        bc->cmd(c, 6);
    }
    int16_t o = (int16_t)((int32_t)hz - (int32_t)(*base & 0x7FFFu) * 1000);
    bc->bfo((int16_t)-o);
    return o;
}
#endif
