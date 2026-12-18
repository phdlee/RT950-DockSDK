/*
 * bcastfm - Si4732 FM broadcast receiver (cec/bcast.h). UP/DOWN step 100 kHz.
 * Needs perms: bcast.
 */
#include "cec_sdk.h"

static uint16_t s_f = 9810;   /* 10 kHz units: 98.10 MHz */
static uint32_t s_t;

static void tune(void)
{
    char b[16];
    if (!bcast) return;
    dk_sprintf(b, sizeof b, "%u.%02u MHz", s_f / 100u, s_f % 100u);
    gfx->fill(120, 0, 240, 24, C_BLACK);          /* the old number may be wider */
    gfx->text_c(120, b, FONT24, C_BLACK, C_YELLOW);
    bcast->tune(SI_FM, s_f, false);
    bcast->audio(SI_FM);
    bcast->volume(40);
    bcast->mute(false);
    dk_log("bcastfm: %u.%02u MHz", s_f / 100u, s_f % 100u);
}

static void draw(void)          /* the signal, twice a second: only lines that paint their own background */
{
    char b[40];
    uint8_t rssi = 0, snr = 0;
    bool stereo = false, valid = false;
    if (bcast && bcast->rsq(SI_FM, &rssi, &snr, &stereo, &valid)) {
        dk_sprintf(b, sizeof b, "RSSI %u  SNR %u  %s%s",
                   rssi, snr, stereo ? "stereo " : "", valid ? "ok" : "");
        gfx->line(180, b, FONT12, C_BLACK, C_WHITE);
    } else gfx->line(180, "", FONT12, C_BLACK, C_WHITE);
    if (bcast && bcast->h.ver >= 3) {
        int n = bcast->fm_count();
        dk_sprintf(b, sizeof b, "fmlist %d stations", n);
        gfx->line(210, b, FONT12, C_BLACK, C_GRAY);
    }
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (key == K_UP && s_f < 10800) { s_f = (uint16_t)(s_f + 10); tune(); draw(); }
    if (key == K_DOWN && s_f > 8750) { s_f = (uint16_t)(s_f - 10); tune(); draw(); }
}

static void on_tick(void)
{
    if (dk->millis() - s_t < 500u) return;
    s_t = dk->millis();
    draw();
}

static void on_exit(void)
{
    if (bcast) {
        bcast->mute(true);
        bcast->audio(-1);
        bcast->power_down();
    }
}

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .exit = on_exit };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("BCAST FM", 0, C_BAR);
    gfx->line(296, "UP/DOWN tune  EXIT quit", FONT12, C_BLACK, C_GRAY);
    if (!bcast) {
        gfx->line(140, "no bcast module", FONT16, C_BLACK, C_RED);
        dk_log("bcastfm: missing");
        return &CB;
    }
    bcast->power_up(SI_FM, 0);
    tune();
    dk_log("bcastfm started");
    draw();
    return &CB;
}
