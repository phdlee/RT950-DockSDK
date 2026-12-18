/*
 * cecscope.h - spectrum and waterfall for Dock apps and skins (sdk/libs/cecscope.c in _SRCS, -I../../sdk/libs). Dock-aware:
 * it draws with gfx and uses mathf (dk_modules() first), no dockc.c needed. (cecdsp.h has a fixed point FFT too.)
 * Range independent: the caller decides what the bins are (an FFT of the receiver audio, an RSSI sweep of any band,
 * the FT8 engine's rows ...); the library turns them into display columns, smooths them, holds peaks, colours them
 * and keeps / draws a waterfall. Memory comes from the caller (XRAM for big waterfalls: sys->xram).
 *
 *   FFT    csc_fft_table(cs, n) once (n = 64..1024, power of two, cs = n floats), then per block: csc_hann(), csc_fft(),
 *          csc_levels() -> 0..255 per bin (floor .. floor + range dB)
 *   cols   csc_cols(): bins [from, to) -> w columns (max of the bins under a column, or interpolated when zoomed in)
 *          csc_smooth(): fast attack / slow decay display values + peak hold with fall
 *   colour csc_palette(pal, style): 256 RGB565 colours (CSC_PAL_*); csc_spec_draw(): bars coloured by height
 *   wf     csc_wf_init / csc_wf_push / csc_wf_draw: a ring of w x h level bytes, newest row on top, drawn straight to
 *          the LCD (no canvas: any height); csc_wf_init4 keeps 16 levels in half the memory
 */
#ifndef CECSCOPE_H
#define CECSCOPE_H
#include "cec_sdk.h"

enum { CSC_PAL_CLASSIC = 0,     /* black - navy - blue - cyan - green - yellow - red - white (radio waterfalls) */
       CSC_PAL_FIRE = 1,        /* black - maroon - red - orange - yellow - white */
       CSC_PAL_OCEAN = 2,       /* black - deep blue - teal - aqua - white */
       CSC_PAL_SPECTRUM = 3 };  /* the bar colours of a spectrum by height: teal - green - yellow - orange - red */

/* spectrum drawing flags */
enum { CSC_FILL = 1, CSC_LINE = 2, CSC_PEAK = 4, CSC_GRID = 8, CSC_GLOW = 16 };

void csc_fft_table(float *cs, int n);                         /* n/2 cosines then n/2 sines of 2 pi k / n */
void csc_hann(float *x, int n, const float *cs);              /* Hann window in place */
void csc_fft(float *re, float *im, int n, const float *cs);   /* in place, radix 2 */
/* bins [from, to) of the FFT -> levels 0..255: 0 = floor_db, 255 = floor_db + range_db (power in dB, 10 log10) */
void csc_levels(const float *re, const float *im, int from, int to, uint8_t *out, float floor_db, float range_db);
void csc_cols(const uint8_t *bins, int n, uint8_t *cols, int w);
void csc_smooth(uint8_t *disp, uint8_t *peak, const uint8_t *cols, int w, int decay, int peak_fall);
uint8_t csc_noise(const uint8_t *cols, int w);                 /* a noise floor estimate (the 25 % quantile) */

void csc_palette(uint16_t pal[256], int style);
uint16_t csc_mix(uint16_t a, uint16_t b, int t);               /* a .. b, t 0..256 */
/* bars at (y, x) w x h: column values 0..255 scaled to h; pal = CSC_PAL_SPECTRUM style; grid every grid_px columns */
void csc_spec_draw(int y, int x, int w, int h, const uint8_t *cols, const uint8_t *peak, const uint16_t *pal,
                   uint16_t bg, uint16_t grid, int grid_px, int flags);

typedef struct { uint8_t *buf; int w, h, head, rows, bits; } csc_wf_t;
void csc_wf_init(csc_wf_t *wf, uint8_t *mem, int w, int h);  /* mem = w * h bytes */
void csc_wf_init4(csc_wf_t *wf, uint8_t *mem, int w, int h); /* 16 levels, mem = w * h / 2 bytes (apps without XRAM) */
void csc_wf_push(csc_wf_t *wf, const uint8_t *row);           /* w level bytes */
void csc_wf_draw(const csc_wf_t *wf, int y, int x, const uint16_t *pal, uint16_t *line);   /* line = w RGB565 scratch */
int  csc_wf_rows(const csc_wf_t *wf);                          /* rows pushed so far (saturates) */

#endif
