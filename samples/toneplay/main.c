/*
 * toneplay - play a square-wave tone on the speaker (cec/audio.h). MENU toggles.
 * Needs perms: audio.
 */
#include "cec_sdk.h"

static uint32_t s_ph;
static int s_on;
static uint16_t s_hz = 1000;

static int fill(uint16_t *dst, int n)
{
    uint32_t step = (uint32_t)s_hz * 65536u / 8000u;
    for (int i = 0; i < n; i++) {
        s_ph += step;
        dst[i] = (s_ph & 0x8000u) ? 0x900 : 0x700;
    }
    return n;
}

static void draw(void)
{
    char b[40];
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("TONE PLAY", 0, C_BAR);
    dk_sprintf(b, sizeof b, "%u Hz  %s", s_hz, s_on ? "ON" : "off");
    gfx->text_c(140, b, FONT24, C_BLACK, s_on ? C_GREEN : C_GRAY);
    gfx->line(280, "MENU toggle  UP/DOWN Hz  EXIT", FONT12, C_BLACK, C_GRAY);
}

static void set_on(int on)
{
    if (!audio) return;
    if (on && !s_on) {
        audio->out_start(8000, fill);
        audio->speaker(true);
        s_on = 1;
        dk_log("toneplay: on %u Hz", s_hz);
    } else if (!on && s_on) {
        audio->out_stop();
        audio->speaker(false);
        s_on = 0;
        dk_log("toneplay: off");
    }
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { set_on(0); dk->quit(); return; }
    if (key == K_MENU) { if (type == EV_PRESS) { set_on(!s_on); draw(); } return; }   /* not while it is held */
    if (key == K_UP && s_hz < 3000) { s_hz = (uint16_t)(s_hz + 100); draw(); dk_log("toneplay: %u", s_hz); }
    if (key == K_DOWN && s_hz > 200) { s_hz = (uint16_t)(s_hz - 100); draw(); dk_log("toneplay: %u", s_hz); }
}

static void on_exit(void) { set_on(0); }

static const cec_app_cb_t CB = { .key = on_key, .exit = on_exit };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    dk_log("toneplay started");
    draw();
    return &CB;
}
