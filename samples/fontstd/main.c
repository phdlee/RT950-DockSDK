/*
 * fontstd - Dock standard fonts via font->open_std (work31, cec/font.h v2).
 * No fonts in the package assets.
 */
#include "cec_sdk.h"

static void draw(void)
{
    cec_font_t f;
    int y = 70;
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("FONT STD", 0, C_BAR);

    if (!font || font->h.ver < 2) {
        gfx->line(140, "needs font v2 (std fonts)", FONT12, C_BLACK, C_RED);
        dk_log("fontstd: no open_std");
        return;
    }
    if (font->open_std(&f, CEC_FONT_S20)) {
        font->text(&f, y, 8, "Barlow S20 title", C_WHITE, C_BLACK);
        y += 28;
    }
    if (font->open_std(&f, CEC_FONT_S14)) {
        font->text(&f, y, 8, "Barlow S14 body text", C_CYAN, C_BLACK);
        y += 22;
    }
    if (font->open_std(&f, CEC_FONT_S11)) {
        font->text(&f, y, 8, "Barlow S11 labels  °±µ", C_GRAY, C_BLACK);
        y += 18;
    }
    if (font->open_std(&f, CEC_FONT_M26)) {
        font->text(&f, y, 8, "145.500", C_YELLOW, C_BLACK);
        y += 34;
    }
    if (font->open_std(&f, CEC_FONT_M16)) {
        font->text(&f, y, 8, "Mono M16  12.345", C_GREEN, C_BLACK);
        y += 24;
    }
    if (font->open_std(&f, CEC_FONT_M11)) {
        font->text(&f, y, 8, "Mono M11 table  ←↑→↓", C_WHITE, C_BLACK);
    }
    dk_log("fontstd: drawn");
    gfx->line(296, "EXIT quit", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS) return;
    if (key == K_EXIT) dk->quit();
}

static void on_event(uint32_t ev, uint32_t arg)
{
    (void)arg;
    if (ev == CEC_AE_RESUME) draw();
}

static const cec_app_cb_t CB = { .key = on_key, .event = on_event };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    dk_log("fontstd started");
    draw();
    return &CB;
}
