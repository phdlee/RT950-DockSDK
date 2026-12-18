/* cec/scope.h - module SCOPE: spectrum and waterfall drawn by the Dock (any frequency range). The receiver audio spectrum is
   computed by the Dock (it takes the audio itself, an FFT in memory the app lends); RSSI sweeps or any other bins go through
   cols(); spectrum() and wf_draw() render straight to the LCD (no canvas needed for the waterfall). Colour styles CEC_PAL_*.
   (sdk/libs/cecscope is the same as a library, for apps that want their own variant.) */
#ifndef CEC_SCOPE_H
#define CEC_SCOPE_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_SCOPE  CEC_FOURCC('S', 'C', 'O', 'P')
#define CEC_SCOPE_VER  1u

enum { CEC_PAL_CLASSIC = 0,     /* waterfall: black - navy - blue - cyan - green - yellow - red - white */
       CEC_PAL_FIRE = 1,        /* black - maroon - red - orange - yellow - white */
       CEC_PAL_OCEAN = 2,       /* black - deep blue - teal - aqua - white */
       CEC_PAL_SPECTRUM = 3 };  /* spectrum bars by height: teal - green - yellow - orange - red */
enum { CEC_SP_FILL = 1, CEC_SP_LINE = 2, CEC_SP_PEAK = 4, CEC_SP_GRID = 8, CEC_SP_GLOW = 16 };   /* spectrum() flags */

typedef struct { uint8_t *buf; int16_t w, h, head, rows; uint8_t bits, pad[3]; } cec_wf_t;   /* a waterfall: w x h levels in buf */

typedef struct {
    cec_mod_hdr_t h;
    /* receiver audio spectrum: the Dock listens to the receiver audio (9600 Hz) and runs an FFT of nfft points (128 / 256 / 512)
       in the work memory the app lends (af_bytes); display AGC inside: the noise sits low, signals rise.
       Dock 2026-12-05: a skin may call it too with its own RAM (CDK_SKIN_RAM .. + CDK_SKIN_RAM_SIZE): the skin's and an app's
       are kept apart - an app's af_begin takes over while it runs, its end gives the skin's back (the skin need not call
       af_begin again); af_frame / af_end act on the caller's own (skin or app) */
    uint32_t (*af_bytes)(int nfft);
    bool (*af_begin)(void *work, uint32_t len, int nfft);             /* start: nfft 128 / 256 / 512, work = af_bytes(nfft) bytes of your RAM; false = bad size or memory */
    void (*af_end)(void);                                             /* stop; your memory is free again */
    /* the newest audio block as w columns 0..255 covering 0 .. span_hz of audio; level_db = audio level dBFS (-60..0);
       1 = a new frame, 0 = nothing new since the last call */
    int  (*af_frame)(uint8_t *cols, int w, uint32_t span_hz, int *level_db);
    /* any bins -> w display columns (max of the bins under a column, interpolated when zoomed in) */
    void (*cols)(const uint8_t *bins, int n, uint8_t *cols, int w);
    /* fast attack / slow decay display values, optional peak hold falling peak_fall per call */
    void (*smooth)(uint8_t *disp, uint8_t *peak, const uint8_t *cols, int w, int decay, int peak_fall);
    uint16_t (*heat)(int style, int v);                                /* colour of level v (0..255) in a style */
    /* bars at (y, x) w x h coloured by height (CEC_PAL_SPECTRUM style recommended), on bg; grid every grid_px columns */
    void (*spectrum)(int y, int x, int w, int h, const uint8_t *cols, const uint8_t *peak, int style, uint16_t bg, int grid_px, int flags);
    /* waterfall in the app's memory: bits 8 (w * h bytes) or 4 (w * h / 2 bytes, 16 levels); newest row on top */
    void (*wf_init)(cec_wf_t *wf, uint8_t *mem, int w, int h, int bits);
    void (*wf_push)(cec_wf_t *wf, const uint8_t *row);                 /* w level bytes */
    void (*wf_draw)(const cec_wf_t *wf, int y, int x, int style);      /* straight to the LCD (any height) */
    /* --- version 1 ends here --- */
} cec_scope_t;

#endif
