/* cec/gfx.h - module GFX: the 240 x 320 RGB565 display (ST7789), drawing, OEM fonts, images, the off-screen canvas.
   x = column 0..239, y = row 0..319; y 0..27 is the status bar (status_bar() redraws it). */
#ifndef CEC_GFX_H
#define CEC_GFX_H
#include "../cec_dock.h"
#include "types.h"

#define CEC_MOD_GFX  CEC_FOURCC('G', 'F', 'X', ' ')
#define CEC_GFX_VER  2u

#ifndef CEC_HOST
#define C_BLACK   0x0000u
#define C_WHITE   0xFFFFu
#define C_BAR     0x2965u
#define C_SEL     0x3377u
#define C_YELLOW  0xFFE0u
#define C_RED     0xF800u
#define C_GREEN   0x07E0u
#define C_BLUE    0x059Bu
#define C_CYAN    0x07FFu
#define C_ORANGE  0xFC00u
#define C_GRAY    0x73AEu
#define C_DKGRAY  0x4208u
#define RGB565(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define FONT12  0x0C          /* 6 x 12 */
#define FONT16  0x10          /* 8 x 16 */
#define FONT24  0x18          /* 13 x 24 */
#endif

typedef struct {
    cec_mod_hdr_t h;
    /* raw LCD: set a window (exclusive end) then push pixels row by row */
    void (*lcd_window)(int x0, int y0, int x1, int y1);
    void (*lcd_push)(const uint16_t *px, uint32_t n);                   /* n pixels into the window set by lcd_window (row by row, RGB565) */
    void (*lcd_push_color)(uint16_t c, uint32_t n);                     /* n pixels of one colour into the window */
    /* primitives (honour the canvas, see canvas_open) */
    void (*fill)(int y, int x, int w, int h, uint16_t c);
    void (*hline)(int y, int x, int w, uint16_t c);                     /* horizontal line of w pixels at (y, x) */
    void (*vline)(int y, int x, int h, uint16_t c);                     /* vertical line of h pixels at (y, x) */
    void (*rect)(int y, int x, int w, int h, uint16_t c);               /* rectangle outline (1 px) */
    void (*circle)(int cx, int cy, int r, int w, uint16_t c);           /* circle outline: centre (cx, cy), radius r, line width w */
    void (*clear)(uint16_t c);                                          /* whole screen in one colour */
    /* OEM bitmap fonts FONT12 / FONT16 / FONT24 */
    int  (*text)(int y, int x, const char *s, int font, uint16_t bg, uint16_t fg);      /* returns the end x */
    int  (*text_width)(const char *s, int font);                        /* width in pixels of s in an OEM font */
    int  (*text_c)(int y, const char *s, int font, uint16_t bg, uint16_t fg);           /* centred */
    void (*big_digits)(int y, int x, const char *s, uint16_t bg);                        /* "0-9 . -" 19 x 26 */
    void (*mid_digits)(int y, int x, const char *s, uint16_t bg);                        /* 8 x 12 digits */
    /* images */
    void (*bitmap)(int y, int x, int w, int h, const uint8_t *bits, uint16_t bg, uint16_t fg);   /* 1 bpp rows, MSB first */
    void (*img565)(int y, int x, int w, int h, const uint16_t *px);     /* an RGB565 image w x h from RAM (little endian pixels, row by row) */
    void (*asset_img)(int y, int x, int w, int h, uint32_t off, uint32_t len);   /* LZ4 packed RGB565 asset of the caller (mkassets.py) */
    void (*spi_img)(int y, int x, int w, int h, uint32_t spi_addr, uint32_t len);/* the same from any SPI address */
    /* Dock widgets */
    void (*status_bar)(void);                                                    /* y 0..27 (a skin may draw it) */
    void (*title)(const char *t, const char *right, uint16_t bg);                /* y 28..51 */
    void (*line)(int y, const char *s, int font, uint16_t bg, uint16_t fg);      /* full-width text line */
    void (*bottom_bar)(void);                                                    /* the main screen's bottom bar */
    /* off-screen canvas (no flicker), at most 240 x 80 pixels; drawing calls inside the box go to it until flush */
    void (*canvas_open)(int x0, int x1, int y0, int y1, uint16_t bg);
    void (*canvas_flush)(void);                                         /* draw the open canvas to the LCD and close it */
    uint16_t (*canvas_read)(int y, int x);                                       /* a pixel of the open canvas (0 none) */
    /* the main menu tile look: a rounded tile in bg with a 40 x 40 4 bit glyph (row() gives 20 bytes per row) */
    void (*tile)(int y, int x, int size, bool sel, uint16_t fg, uint16_t bg, void (*row)(void *ctx, int r, uint8_t out[20]), void *ctx);
    /* --- version 1 ends here --- */
    void (*std_status_bar)(bool gap);                                   /* v2: the Dock's standard 20 px status bar (y 0..19); gap: also clear y 20..27 */
    /* --- version 2 ends here --- */
} cec_gfx_t;

#endif
