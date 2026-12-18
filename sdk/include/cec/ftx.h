/* cec/ftx.h - module FTX: the FT8 / FT4 engine (ft8_lib based receive front end, decoder, tone maker, keyed TX).
   One engine at a time. The waterfall memory comes from the app (FT8 29920 B, FT4 13992 B); the work memory is the Dock's.
   Push receiver audio (audio->in_start, converted to int16 9600 Hz) from tick(), not from the interrupt. */
#ifndef CEC_FTX_H
#define CEC_FTX_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_FTX  CEC_FOURCC('F', 'T', 'X', ' ')
#define CEC_FTX_VER  3u

typedef struct {
    cec_mod_hdr_t h;
    size_t (*wf_bytes)(int proto);                     /* FTX_FT8 / FTX_FT4 */
    bool (*begin)(int proto, uint8_t *wf, size_t len);                  /* start an engine: proto FTX_FT8 / FTX_FT4, wf = the app's waterfall buffer of wf_bytes(proto) bytes (app RAM); false = busy / bad buffer */
    void (*end)(void);                                                  /* stop the engine */
    void (*slot_start)(void);                          /* UTC 0/15/30/45 s (FT8), 7.5 s steps (FT4) */
    void (*push)(const int16_t *x, int n);                              /* n samples of receiver audio, int16 at 9600 Hz (call from tick, not from the audio interrupt) */
    bool (*full)(void);                                /* capture complete -> decode */
    const uint8_t *(*last_row)(int *nbins);            /* waterfall row (0.5 dB steps) */
    void (*decode_start)(void);                                         /* start decoding the captured slot (when full() is true) */
    bool (*decode_step)(cec_ftx_line_t *out, int *n_out);   /* true = call again (from tick) */
    int  (*make_tones)(int proto, const char *text, uint8_t *tones);   /* 79 / 105 tones, 0 = bad text */
    bool (*tx_start)(int proto, const uint8_t *tones, uint32_t dial_f10, uint16_t audio_hz);   /* CEC_P_TX */
    bool (*tx_busy)(void);                                              /* a transmission is running */
    void (*tx_abort)(void);                                             /* stop the transmission now */
    /* --- version 1 ends here --- */
    int  (*blocks)(void);                              /* waterfall rows (symbols) collected in this slot */
    const uint8_t *(*row)(int block);                  /* row of a collected block (last_row's nbins bytes), NULL = none */
    void (*hash_clear)(void);                          /* forget the call sign hashes (<...> resolution) */
    uint8_t (*tx_progress)(void);                      /* 0..100 % of the running transmission */
    int  (*candidates)(void);                          /* candidates of the last decode */
    /* --- version 2 ends here --- */
    /* version 3 (Dock 1.3, 2026-12-12): the TX correction of a band (Hz: the audio sent = the wanted audio - it), one per band
       for all digital apps - the radio's own frequency error. get: false = never set (an app may move its old value in with set) */
    bool (*tx_cal_get)(uint32_t f10, int *hz);
    bool (*tx_cal_set)(uint32_t f10, int hz);                           /* CEC_P_TX; -3000 .. 3000 */
    /* --- version 3 ends here --- */
} cec_ftx_t;

#endif
