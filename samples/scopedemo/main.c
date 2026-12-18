/*
 * scopedemo - AF spectrum bars with the Dock's scope module (cec/scope.h).
 * Tunes FM and draws spectrum(); needs perms: radio.
 */
#include "cec_sdk.h"

static uint8_t s_work[8192] __attribute__((aligned(8)));
#define W 240                                     /* spectrum() reads one value per pixel column */
static uint8_t s_cols[W], s_disp[W], s_peak[W];
static uint32_t s_t;
static int s_ok;

static void draw_frame(void)
{
    char b[32];
    int level = 0;
    if (!s_ok || !scope) return;
    if (scope->af_frame(s_cols, W, 3000u, &level) != 1) return;
    scope->smooth(s_disp, s_peak, s_cols, W, 4, 2);
    scope->spectrum(80, 0, W, 100, s_disp, s_peak, CEC_PAL_SPECTRUM, C_BLACK, 20,
                    CEC_SP_FILL | CEC_SP_PEAK | CEC_SP_GRID);
    dk_sprintf(b, sizeof b, "AF  %d dBFS", level);
    gfx->line(200, b, FONT12, C_BLACK, C_WHITE);
}

static void draw_chrome(void)
{
    gfx->fill(20, 0, 240, 60, C_BLACK);
    gfx->title("SCOPE DEMO", "145.500 FM", C_BAR);
    gfx->line(296, "EXIT quit", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS) return;
    if (key == K_EXIT) dk->quit();
}

static void on_tick(void)
{
    if (dk->millis() - s_t < 50u) return;
    s_t = dk->millis();
    draw_frame();
}

static void on_exit(void)
{
    if (scope) scope->af_end();
}

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .exit = on_exit };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    gfx->clear(C_BLACK);
    gfx->status_bar();
    draw_chrome();
    if (!scope || !radio) {
        gfx->line(140, "needs scope + radio", FONT16, C_BLACK, C_RED);
        dk_log("scopedemo: missing module");
        return &CB;
    }
    {
        uint32_t need = scope->af_bytes(128);
        if (need > sizeof s_work || !scope->af_begin(s_work, need, 128)) {
            gfx->line(140, "af_begin failed", FONT16, C_BLACK, C_RED);
            dk_log("scopedemo: af_begin fail need=%lu", (unsigned long)need);
            return &CB;
        }
    }
    radio->rx_tune(14550000u, RX_FM);
    s_ok = 1;
    dk_log("scopedemo started");
    return &CB;
}
