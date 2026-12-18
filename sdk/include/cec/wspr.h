/* cec/wspr.h - module WSPR: WSPR receive (2 minute slots; memory from the app, WSPR_MEM_BYTES = 22880) and transmit (version 3). */
#ifndef CEC_WSPR_H
#define CEC_WSPR_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_WSPR  CEC_FOURCC('W', 'S', 'P', 'R')
#define CEC_WSPR_VER  3u
#define CEC_WSPR_MEM  22880u
#define CEC_WSPR_NBIN 137u                             /* 1.4648 Hz bins, centre bin 68 = 1500 Hz audio */

typedef struct {
    cec_mod_hdr_t h;
    bool (*begin)(uint8_t *mem, size_t len);                            /* start: mem = the app's buffer of CEC_WSPR_MEM bytes; false = busy / bad buffer */
    void (*end)(void);                                                  /* stop */
    void (*slot_start)(void);                          /* even UTC minute */
    void (*push)(const int16_t *x, int n);                              /* n samples, int16 9600 Hz, from tick */
    bool (*full)(void);                                                 /* the 2 minute capture is complete: decode now */
    void (*decode_start)(void);                                         /* start decoding */
    bool (*decode_step)(cec_wspr_line_t *out, int *n_out);              /* one step of the decoder: true = call again; finished lines in out (count in *n_out) */
    /* --- version 1 ends here --- */
    int  (*steps)(void);                               /* spectrum steps (half symbols) collected in this slot */
    const uint8_t *(*row)(int step, uint8_t *tmp);     /* step as CEC_WSPR_NBIN 4 bit values (0..15) in tmp, NULL = none */
    int  (*candidates)(void);                          /* candidates of the last decode */
    /* --- version 2 ends here --- */
    /* Transmit: 4-FSK of the carrier itself, as the Dock's FT8 / FT4 (no FM, no audio): 162 symbols of 8192 / 12000 s = 110.6 s,
       tones 1.4648 Hz apart around dial + audio_hz. The Dock does the timing; the app makes the symbols and picks the moment
       (1 s after an even UTC minute). Needs CEC_P_TX. Check h.ver >= 3. */
    bool (*tx_ok)(uint32_t dial_f10);                                   /* this radio can send WSPR on this dial frequency (10 Hz units) */
    bool (*tx_start)(const uint8_t *sym162, uint32_t dial_f10, uint16_t audio_hz, uint8_t power);   /* symbols 0..3 (copied), audio_hz
                                                                           1400..1600, power 0 high / 1 mid / 2 low; false = refused */
    bool (*tx_busy)(void);                                              /* true until the transmission has ended */
    void (*tx_abort)(void);                                             /* stop at once */
    uint8_t (*tx_progress)(void);                                       /* 0..100 % */
    /* --- version 3 ends here --- */
} cec_wspr_t;

#endif
