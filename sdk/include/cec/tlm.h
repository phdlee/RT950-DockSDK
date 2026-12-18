/* cec/tlm.h - module TLM (Dock 2026-11-30+, work12): satellite telemetry from the receiver audio - AX.25 frames at 1200 baud AFSK
   (Bell 202, 1200 / 2200 Hz: the ISS packet digipeater 145.825 MHz and the many CubeSats that beacon on FM), every frame with a
   good FCS kept in the app's memory with its time, its addresses parsed. The Dock demodulates in the audio interrupt (nothing is
   lost while the app draws); when the APRS receiver runs already its frames are shared. One audio decoder service at a time
   (decode / hfdec / dv / tlm). Receive FM on the satellite's downlink (Doppler corrected) and start. */
#ifndef CEC_TLM_H
#define CEC_TLM_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_TLM  CEC_FOURCC('T', 'L', 'M', ' ')
#define CEC_TLM_VER  1u

enum { CEC_TLM_AX25_1200 = 0 };

typedef struct {
    uint8_t running, mode, dcd, sig;   /* on, CEC_TLM_*, HDLC flags heard in the last 0.5 s (a packet signal), audio level 0..100 */
    uint32_t frames, bad, flags;       /* good frames, frames with a bad FCS, HDLC flags (sync) since start */
    int8_t level_db, pad[3];           /* audio level dBFS */
    uint32_t last_ms;                  /* ms since start at the last good frame, 0 none */
} cec_tlm_state_t;                     /* 24 bytes */

typedef struct {
    uint32_t t_ms;                     /* ms since start */
    uint16_t len;                      /* the whole frame without the FCS */
    uint8_t pid, ndigi;                /* protocol id (0xF0 no layer 3), digipeaters in the path */
    char dst[10], src[10];             /* "CQ" "RS0ISS-4" ... (SSID appended when not 0) */
    char digi[2][10];                  /* the first two digipeaters ("*" appended: repeated) */
    uint16_t info_len, pad;
    uint8_t info[160];                 /* the information field (telemetry, often binary: show hex) */
} cec_tlm_frame_t;                     /* 216 bytes */

typedef struct {
    cec_mod_hdr_t h;
    uint32_t (*mem_bytes)(int mode, int frames);                 /* the app memory start() needs to keep `frames` frames */
    int  (*start)(int mode, uint8_t *mem, uint32_t len);         /* 0 ok, -1 bad mode, -2 memory (app RAM, too small), -3 busy */
    void (*stop)(void);                                   /* end it and give the app's memory back (also done when the app ends) */
    void (*state)(cec_tlm_state_t *out);                    /* what it is doing now: copied into *out */
    int  (*count)(void);                                         /* frames kept (the oldest drop out) */
    bool (*frame)(int i, cec_tlm_frame_t *out);                  /* i = 0 the newest */
    /* --- version 1 ends here --- */
} cec_tlm_t;

#endif
