/*
 * skindemo / menu.c - the APP component of the skin package. Two entries:
 *   id 0: replaces the Dock's main menu (screen CEC_SCR_LAUNCHER = 4) while this skin is the active skin: MENU on the
 *         main screen opens this list instead of the icon grid
 *   id 1: a screen of its own, id 51 (dk->screen_open(51) from anywhere opens it)
 */
#include "cec_sdk.h"

static int s_entry, s_sel;
static const char *const ITEMS[] = { "System Settings", "Apps", "Spectrum", "Radio", "About this skin", "Dock main menu" };
#define N (int)(sizeof ITEMS / sizeof ITEMS[0])

static void draw(void)
{
    gfx->clear(C_BLACK);
    gfx->status_bar();
    if (s_entry == 1) {
        gfx->title("ABOUT", 0, RGB565(120, 80, 0));
        gfx->line(80, "Skin Demo package", FONT16, C_BLACK, RGB565(255, 176, 0));
        gfx->line(104, "skin component + app component", FONT12, C_BLACK, C_WHITE);
        gfx->line(120, "this is skin screen 51", FONT12, C_BLACK, C_WHITE);
        gfx->line(290, "EXIT back", FONT12, C_BLACK, C_GRAY);
        return;
    }
    gfx->title("AMBER MENU", 0, RGB565(120, 80, 0));
    for (int i = 0; i < N; i++) {
        uint16_t bg = i == s_sel ? RGB565(255, 176, 0) : C_BLACK;
        gfx->fill(60 + i * 30, 0, 240, 28, bg);
        gfx->text(66 + i * 30, 12, ITEMS[i], FONT16, bg, i == s_sel ? C_BLACK : RGB565(255, 176, 0));
    }
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (s_entry == 1) return;
    if (key == K_UP) s_sel = (s_sel + N - 1) % N;
    else if (key == K_DOWN) s_sel = (s_sel + 1) % N;
    else if (key == K_MENU) {
        static const int SCR[] = { CEC_SCR_MENU, CEC_SCR_APPS, CEC_SCR_SPECTRUM, CEC_SCR_RADIO, 51, CEC_SCR_LAUNCHER };
        dk_log("menu -> screen %d", SCR[s_sel]);
        dk->screen_open(SCR[s_sel], 0);          /* CEC_SCR_LAUNCHER from here = the Dock's own grid (this app replaces it) */
        return;
    }
    draw();
}

static const cec_app_cb_t CB = { .key = on_key };

const void *dock_main(int entry)
{
    dk_modules();
    s_entry = entry;
    dk_log("skin app entry %d", entry);
    draw();
    return &CB;
}
