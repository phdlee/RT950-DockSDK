/* cec/audio.h - module AUDIO: receiver audio in (ADC 9600 Hz), DAC audio out, speaker amplifier, counters. The callbacks
   run in interrupt context: no drawing, no SPI, no logging there. */
#ifndef CEC_AUDIO_H
#define CEC_AUDIO_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_AUDIO  CEC_FOURCC('A', 'U', 'D', ' ')
#define CEC_AUDIO_VER  1u

typedef struct {
    cec_mod_hdr_t h;
    void (*speaker)(bool on);                                           /* speaker amplifier on / off (switched off when the app ends) */
    void (*in_start)(void (*cb)(const uint16_t *s, int n));     /* 12 bit (0..4095), blocks of 2048 */
    void (*in_stop)(void);                                              /* stop the audio input */
    void (*out_start)(uint32_t rate_hz, int (*fill)(uint16_t *dst, int n));   /* 12 bit, mid 0x800 */
    void (*out_stop)(void);                                             /* stop the DAC output */
    void (*stats)(cec_audio_stats_t *out);                              /* counters since power on (blocks in / out, underruns, TX time) */
    uint8_t (*vox_level)(void);                       /* microphone envelope (the mic audio itself cannot be sampled) */
    void (*rx_direct)(int mode);                      /* RXD_NORMAL / RXD_LOW / RXD_OFF: the receiver's own audio path */
    /* --- version 1 ends here --- */
} cec_audio_t;

#endif
