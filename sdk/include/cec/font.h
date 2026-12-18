/* cec/font.h - module FONT: anti-aliased proportional UTF-8 fonts (CFNT, made by sdk/tools/mkfontpack.py). The font state
   is the caller's (cec_font_t, 16 bytes); the data stays where it is (the package's assets or a disk0 file). */
#ifndef CEC_FONT_H
#define CEC_FONT_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_FONT  CEC_FOURCC('F', 'O', 'N', 'T')
#define CEC_FONT_VER  2u

/* work31: the Dock's standard fonts - in the radio's SPI flash (0x038000), written by the Manager on connecting (sdk/fonts,
   sdk/tools/mkstdfonts.py). USE THESE instead of fonts in the package's assets: every package used to carry the same ~25 KB.
   ASCII 0x20..0x7E plus  S: °±²µ·ΔΩπ…√∞≈   M: °±²µ·ΓΔΩθλπ…←↑→↓√∞≈▲▼✓ */
enum {
    CEC_FONT_S11 = 0,       /* Barlow Semi Condensed SemiBold 11 px - small text, labels, key bars */
    CEC_FONT_S14 = 1,       /* ... 14 px - body text, list rows */
    CEC_FONT_S20 = 2,       /* ... 20 px - titles */
    CEC_FONT_M11 = 3,       /* JetBrains Mono Bold 11 px, tabular - small numbers, tables */
    CEC_FONT_M16 = 4,       /* ... 16 px - numbers, frequencies */
    CEC_FONT_M26 = 5,       /* ... 26 px - big numbers */
    CEC_FONT_STD_N = 6
};

typedef struct {
    cec_mod_hdr_t h;
    bool (*open_asset)(cec_font_t *f, uint32_t asset_off);    /* a CFNT blob in the caller's assets */
    bool (*open_file)(cec_font_t *f, const char *name);       /* a CFNT file in disk0 */
    bool (*open_spi)(cec_font_t *f, uint32_t spi_addr);                 /* a CFNT font at an SPI address (e.g. dk->asset_addr() + offset) */
    int  (*text)(const cec_font_t *f, int y, int x, const char *utf8, uint16_t fg, uint16_t bg);   /* bg CEC_BG_CANVAS = over the canvas */
    int  (*width)(const cec_font_t *f, const char *utf8);               /* advance width of a UTF-8 string in pixels */
    int  (*ink)(const cec_font_t *f, const char *utf8, int *left, int *right); /* columns that really have ink: [left, right) from the pen; returns right - left */
    /* --- version 1 ends here --- */
    /* version 2 (work31, Dock 2026-12-08): a standard font (CEC_FONT_*). false = not in this radio yet (connect the Manager once:
       it writes them) or a bad id - check font->h.ver >= 2 first; an app may keep one asset font as its fallback */
    bool (*open_std)(cec_font_t *f, int id);
    /* --- version 2 ends here --- */
} cec_font_mod_t;

#endif
