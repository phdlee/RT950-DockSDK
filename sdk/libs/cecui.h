/*
 * cecui.h - a small UI toolkit for apps and skins that want a modern, dense look (thin status bar, outlined cards, chips, dot meters, hint bar), header only.
 * Own design (palettes, metrics and drawing code are ours); fonts are CFNT fonts you pass in (made by sdk/tools/mkfontpack.py, cec/font.h), with the built-in font as fallback.
 *
 *   - Band renderer: the canvas of the radio is at most 240 x 80 pixels, so a whole screen is drawn in bands: cui_bands() opens a canvas per band and calls your
 *     draw function once for each; every element asks cui_vis() first and is skipped when it lies outside the band (so a band costs only what is in it).
 *   - Themes: four palettes (dark, night = red on black for the dark, day, cyber). cui_theme(n).
 *   - Layout: status bar 20 px (rows 0..18 + a rule), content 20..299, hint bar 300..319.
 * Needs cec_appkit.h (api, snprintf) and skins/common/skinkit.h style helpers are NOT required.
 */
#ifndef CECUI_H
#define CECUI_H
#include "cec_appkit.h"
#pragma GCC diagnostic ignored "-Wunused-function"

typedef struct {
    uint16_t bg, card, rule, text, muted, dim, edge;         /* edge: neutral card border */
    uint16_t slot[3];                                         /* accent of slot A / B / C */
    uint16_t rx, tx, warn, ok;                                /* receiving, transmitting, warning, good */
    uint16_t onacc;                                           /* text on a filled accent */
} cui_theme_t;

#define CUI_RGB(r, g, b) RGB565(r, g, b)
static const cui_theme_t CUI_THEMES[4] = {
    /* 0 dark  */ { CUI_RGB(8, 12, 16), CUI_RGB(16, 20, 24), CUI_RGB(41, 44, 49), CUI_RGB(246, 242, 246), CUI_RGB(139, 141, 156), CUI_RGB(52, 56, 64), CUI_RGB(41, 44, 49),
                    { CUI_RGB(74, 161, 255), CUI_RGB(255, 190, 40), CUI_RGB(170, 150, 255) }, CUI_RGB(123, 226, 139), CUI_RGB(255, 92, 92), CUI_RGB(255, 190, 40), CUI_RGB(123, 226, 139), CUI_RGB(8, 12, 16) },
    /* 1 night */ { CUI_RGB(0, 0, 0), CUI_RGB(0, 0, 0), CUI_RGB(255, 0, 0), CUI_RGB(255, 0, 0), CUI_RGB(200, 0, 0), CUI_RGB(70, 0, 0), CUI_RGB(120, 0, 0),
                    { CUI_RGB(255, 0, 0), CUI_RGB(255, 0, 0), CUI_RGB(255, 0, 0) }, CUI_RGB(255, 0, 0), CUI_RGB(255, 0, 0), CUI_RGB(255, 0, 0), CUI_RGB(255, 0, 0), CUI_RGB(0, 0, 0) },
    /* 2 day   */ { CUI_RGB(255, 255, 255), CUI_RGB(238, 242, 246), CUI_RGB(180, 190, 197), CUI_RGB(8, 12, 16), CUI_RGB(57, 68, 82), CUI_RGB(190, 198, 206), CUI_RGB(180, 190, 197),
                    { CUI_RGB(0, 85, 197), CUI_RGB(176, 110, 0), CUI_RGB(90, 60, 200) }, CUI_RGB(8, 121, 41), CUI_RGB(200, 30, 30), CUI_RGB(176, 110, 0), CUI_RGB(8, 121, 41), CUI_RGB(255, 255, 255) },
    /* 3 cyber */ { CUI_RGB(8, 4, 16), CUI_RGB(16, 8, 32), CUI_RGB(255, 40, 213), CUI_RGB(189, 165, 222), CUI_RGB(140, 120, 180), CUI_RGB(50, 36, 80), CUI_RGB(57, 36, 98),
                    { CUI_RGB(0, 242, 255), CUI_RGB(255, 225, 40), CUI_RGB(255, 40, 213) }, CUI_RGB(255, 40, 213), CUI_RGB(255, 60, 90), CUI_RGB(255, 225, 40), CUI_RGB(0, 242, 255), CUI_RGB(8, 4, 16) },
};
static const cui_theme_t *CUI;                                /* the active theme */
static inline void cui_theme(int n) { CUI = &CUI_THEMES[n & 3]; }
/* the palette the user chose in the radio (API 12 theme_get), 0 when the host is older */
static inline void cui_theme_auto(void) { cui_theme(api->version >= 12 ? api->theme_get() : 0); }

/* ---- band renderer ---- */
static int cui_y0, cui_y1;                                    /* the band being drawn */
static inline int cui_vis(int y, int h) { return y < cui_y1 && y + h > cui_y0; }
static void cui_bands(int ya, int yb, int band_h, uint16_t bg, void (*draw)(void))
{
    for (int y = ya; y < yb; y += band_h) {
        cui_y0 = y; cui_y1 = y + band_h < yb ? y + band_h : yb;
        api->face->canvas_open(0, 240, cui_y0, cui_y1, bg);
        draw();
        api->face->canvas_flush();
    }
    cui_y0 = 0; cui_y1 = 320;                                 /* outside a band everything is visible (direct drawing) */
}

/* ---- fonts: a CFNT font or the built-in one ---- */
typedef struct { cec_font_t f; uint8_t ok; int8_t fb; } cui_font_t;      /* fb: built-in FONT12 / 16 / 24 used when the font is missing */
static inline void cui_font_open(cui_font_t *c, uint32_t asset_off, int fallback)
{
    c->ok = api->version >= 8 && api->font_open_asset(&c->f, asset_off); c->fb = (int8_t)fallback;
}
static inline int cui_w(const cui_font_t *c, const char *s) { return c->ok ? api->font_width(&c->f, s) : api->text_width(s, c->fb); }
static inline int cui_h(const cui_font_t *c) { return c->ok ? c->f.height : c->fb; }
/* text with its top at y, x = left edge; align 0 left, 1 right (x = right edge), 2 centre (x = centre). Skipped outside the band. Returns the end x. */
static int cui_text(const cui_font_t *c, int y, int x, const char *s, uint16_t fg, uint16_t bg, int align)
{
    if (!cui_vis(y, cui_h(c))) return x;
    int w = cui_w(c, s);
    if (align == 1) x -= w; else if (align == 2) x -= w / 2;
    return c->ok ? api->font_text(&c->f, y, x, s, fg, CEC_BG_CANVAS) : api->text(y, x, s, c->fb, bg, fg);      /* the CFNT text is transparent over the band canvas */
}

/* ---- shapes ---- */
static void cui_fill(int y, int x, int w, int h, uint16_t c) { if (cui_vis(y, h)) api->fill(y, x, w, h, c); }
/* rounded rectangle with a 1 px border: radius 3-4 looks right at this size (corner pixels cut to the surrounding colour `outer`) */
static void cui_card(int y, int x, int w, int h, uint16_t fill, uint16_t border, uint16_t outer)
{
    if (!cui_vis(y, h)) return;
    api->fill(y, x, w, h, border);
    api->fill(y + 1, x + 1, w - 2, h - 2, fill);
    static const uint8_t cut[4] = { 3, 2, 1, 1 };            /* corner: pixels removed on rows 0..3 of the border box */
    for (int k = 0; k < 4; k++) {
        api->fill(y + k, x, cut[k], 1, outer); api->fill(y + k, x + w - cut[k], cut[k], 1, outer);
        api->fill(y + h - 1 - k, x, cut[k], 1, outer); api->fill(y + h - 1 - k, x + w - cut[k], cut[k], 1, outer);
    }
    api->fill(y + 1, x + 1, 2, 1, border); api->fill(y + 1, x + w - 3, 2, 1, border);                   /* the rounded border follows the cut */
    api->fill(y + h - 2, x + 1, 2, 1, border); api->fill(y + h - 2, x + w - 3, 2, 1, border);
    api->fill(y + 2, x + 1, 1, 1, border); api->fill(y + 2, x + w - 2, 1, 1, border);
    api->fill(y + h - 3, x + 1, 1, 1, border); api->fill(y + h - 3, x + w - 2, 1, 1, border);
}
/* chip: an outlined cell with centred text; returns x + w */
static int cui_chip(const cui_font_t *f, int y, int x, int w, int h, const char *s, uint16_t fg, uint16_t edge, uint16_t bg)
{
    if (cui_vis(y, h)) {
        api->rect(y, x, w, h, edge);
        api->fill(y + 1, x + 1, w - 2, h - 2, bg);
        cui_text(f, y + (h - cui_h(f)) / 2, x + w / 2, s, fg, bg, 2);
    }
    return x + w;
}
/* slot badge: the letter in a small box, filled (selected) or outlined */
static void cui_badge(const cui_font_t *f, int y, int x, char letter, uint16_t col, int filled, uint16_t bg, uint16_t ink)
{
    char s[2] = { letter, 0 };
    if (!cui_vis(y, 13)) return;
    if (filled) { api->fill(y, x, 14, 13, col); cui_text(f, y - 3, x + 7, s, ink, col, 2); }
    else { api->rect(y, x, 14, 13, col); api->fill(y + 1, x + 1, 12, 11, bg); cui_text(f, y - 3, x + 7, s, col, bg, 2); }
}
/* dot meter: n dots of 8 x 8, `on` of them lit */
static void cui_dots(int y, int x, int n, int on, uint16_t c_on, uint16_t c_off, uint16_t bg)
{
    if (!cui_vis(y, 8)) return;
    for (int i = 0; i < n; i++) {
        int dx = x + i * 10;
        uint16_t c = i < on ? c_on : c_off;
        api->fill(y + 1, dx, 8, 6, c); api->fill(y, dx + 1, 6, 8, c);
        api->fill(y, dx, 1, 1, bg); api->fill(y, dx + 7, 1, 1, bg); api->fill(y + 7, dx, 1, 1, bg); api->fill(y + 7, dx + 7, 1, 1, bg);
    }
}

/* ---- bars ---- */
/* status bar: rows 0..19 (20 px incl. the rule). left / centre text, right: the callbacks draw icons (see cui_icon_*) */
static void cui_status_begin(void) { cui_fill(0, 0, 240, 19, CUI->bg); cui_fill(19, 0, 240, 1, CUI->rule); }
static void cui_icon_gps(int y, int x, uint16_t c, uint16_t bg)            /* crosshair with a dot: 13 x 13 */
{
    if (!cui_vis(y, 13)) return;
    api->fill(y + 6, x, 13, 1, c); api->fill(y, x + 6, 1, 13, c); api->fill(y + 4, x + 4, 5, 5, c); api->fill(y + 5, x + 5, 3, 3, bg); api->fill(y + 6, x + 6, 1, 1, c);
}
static void cui_icon_batt(int y, int x, int pct, uint16_t c, uint16_t bg)  /* 24 x 11 */
{
    if (!cui_vis(y, 11)) return;
    api->rect(y, x, 22, 11, c); api->fill(y + 3, x + 22, 2, 5, c); api->fill(y + 1, x + 1, 20, 9, bg);
    int w = 18 * pct / 100; if (w > 0) api->fill(y + 2, x + 2, w, 7, c);
}
/* hint bar: rows 300..319, three segments: left (key + action), centre, right. Each segment is { key, action } drawn "key action" with the key emphasised */
static void cui_hint_begin(void) { cui_fill(300, 0, 240, 1, CUI->rule); cui_fill(301, 0, 240, 19, CUI->bg); }
static void cui_hint(const cui_font_t *kf, const cui_font_t *af, int x, int align, const char *key, const char *act)
{
    int kw = cui_w(kf, key), aw = cui_w(af, act), gap = key[0] && act[0] ? 5 : 0, w = kw + gap + aw;
    int x0 = align == 1 ? x - w : align == 2 ? x - w / 2 : x;
    cui_text(kf, 301, x0, key, CUI->text, CUI->bg, 0);
    cui_text(af, 301, x0 + kw + gap, act, CUI->muted, CUI->bg, 0);
}

/* ---- standard screen parts (Ferrite-like list screens) ---- */
/* one font set per screen: regular and bold text at the same size (a 19 px cell is about 14 px text), plus optional big / mid digit fonts */
typedef struct { cui_font_t ui, uib; } cui_fonts_t;
/* the status bar of a screen with a title on the left, the time in the middle and GPS / battery on the right (call it inside a band, it draws rows 0..19) */
static void cui_status(const cui_fonts_t *f, const char *title)
{
    cui_status_begin();
    cui_text(&f->ui, 0, 6, title, CUI->text, CUI->bg, 0);
    cec_utc_t u; char b[12];
    if (api->utc(&u)) snprintf(b, sizeof b, "%02u:%02uZ", u.hh, u.mm); else snprintf(b, sizeof b, "--:--");
    cui_text(&f->uib, 0, 120, b, CUI->text, CUI->bg, 2);
    cec_power_t p; memset(&p, 0, sizeof p);
    if (api->version >= 12) api->power_info(&p); else { p.batt_pct = api->battery_pct(); p.flags = 0; }
    cui_icon_batt(4, 210, p.batt_pct, p.batt_pct < 20 ? CUI->tx : CUI->ok, CUI->bg);
    if (p.flags & 4) cui_icon_gps(3, 190, CUI->ok, CUI->bg);
}
/* the line under the status bar: a short text on the left (e.g. "21 channels") and one on the right, muted; rows 22..39 */
static void cui_subhead(const cui_fonts_t *f, const char *left, const char *right)
{
    cui_fill(21, 0, 240, 19, CUI->bg);
    cui_text(&f->ui, 21, 6, left, CUI->muted, CUI->bg, 0);
    cui_text(&f->ui, 21, 234, right, CUI->muted, CUI->bg, 1);
}
/* a list row of height h at y: selected = filled with the accent colour (dark text), else plain; left text, optional right text, optional tag box after the left text */
static void cui_row(const cui_fonts_t *f, int y, int h, int sel, const char *left, const char *tag, const char *right)
{
    if (!cui_vis(y, h)) return;
    uint16_t bg = sel ? CUI->slot[0] : CUI->bg, fg = sel ? CUI->onacc : CUI->text, mu = sel ? CUI->onacc : CUI->muted;
    api->fill(y, 0, 240, h, bg);
    int ty = y + (h - cui_h(&f->ui)) / 2;
    int x = cui_text(&f->ui, ty, 8, left, fg, bg, 0);
    if (tag && tag[0]) { int w = cui_w(&f->ui, tag) + 8; api->rect(ty + 2, x + 8, w, cui_h(&f->ui) - 4, sel ? CUI->onacc : CUI->warn); cui_text(&f->ui, ty, x + 12, tag, sel ? CUI->onacc : CUI->warn, bg, 0); }
    if (right && right[0]) cui_text(&f->ui, ty, 232, right, mu, bg, 1);
}
/* the hint bar with up to three segments: left, middle (centred), right (right aligned); key text bold, action muted */
static void cui_hints3(const cui_fonts_t *f, const char *k1, const char *a1, const char *k2, const char *a2, const char *k3, const char *a3)
{
    cui_hint_begin();
    cui_hint(&f->uib, &f->ui, 6, 0, k1, a1);
    cui_hint(&f->uib, &f->ui, 120, 2, k2, a2);
    cui_hint(&f->uib, &f->ui, 234, 1, k3, a3);
}
/* open the two fonts of a screen from asset offsets */
static void cui_fonts_open(cui_fonts_t *f, uint32_t ui_off, uint32_t uib_off) { cui_font_open(&f->ui, ui_off, FONT12); cui_font_open(&f->uib, uib_off, FONT12); }
#endif
