/*
 * decodesvc - FT8 with the Dock's decode service (cec/decode.h): the app tunes the receiver and lends the memory; the Dock takes
 * the receiver audio, keeps the slot clock (GPS, else a strong signal's start, else 0 = "a slot starts now"), decodes and keeps
 * the lines (the strongest when they do not all fit) and draws the engine's waterfall. UP / DOWN band, 0 mark, EXIT leave.
 */
#include "cec_sdk.h"

static uint8_t mem[29920 + 10 * sizeof(cec_dec_line_t)] __attribute__((aligned(8)));   /* the engine + 10 lines */
static const uint32_t BANDS[] = { 1810000u, 707400u, 1407400u, 2107400u };               /* dial, 10 Hz units */
static int band;
static uint32_t shown = 0xFFFFFFFFu, t_wf;

static void tune(void)
{
    radio->rx_tune(BANDS[band], RX_DSB);
    char b[24]; dk_sprintf(b, sizeof b, "FT8 %lu.%03lu", (unsigned long)(BANDS[band] / 100000u), (unsigned long)(BANDS[band] / 100u % 1000u));
    gfx->title(b, "Dock decode", C_BAR);
    dk_log("decodesvc: dial %lu", (unsigned long)BANDS[band]);
}
static void draw_lines(void)
{
    cec_dec_line_t l[8];
    int n = decode->lines(l, 8);
    for (int i = 0; i < 8; i++) {
        char b[48];
        if (i < n) dk_sprintf(b, sizeof b, "%02u%02u %+3d %4u %s", l[i].hh, l[i].mm, l[i].snr, l[i].hz, l[i].text);
        else b[0] = 0;
        gfx->line(186 + i * 16, b, FONT12, C_BLACK, i < n ? C_WHITE : C_GRAY);
    }
}
static void key(uint8_t type, uint8_t k)
{
    if (type != EV_PRESS) return;
    if (k == K_EXIT) { dk->quit(); return; }
    if (k == K_UP || k == K_DOWN) { band = (band + (k == K_UP ? 1 : 3)) % 4; tune(); }
    if (keys->digit(k) == 0) decode->clock_mark(0);
}
static void tick(void)
{
    cec_dec_state_t s;
    decode->state(&s);
    if (s.total != shown) { shown = s.total; draw_lines(); dk_log("decodesvc: %lu lines, kept %u", (unsigned long)s.total, s.kept); }
    if (dk->millis() - t_wf > 300u) { t_wf = dk->millis(); decode->wf_draw(56, 0, 240, 124, CEC_PAL_CLASSIC); }
}
static void on_exit(void) { decode->stop(); }
static const cec_app_cb_t CB = { .key = key, .tick = tick, .exit = on_exit };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    gfx->clear(C_BLACK); gfx->status_bar();
    if (!decode || !scope) { gfx->line(140, "needs the Dock of 2026-11-28", FONT16, C_BLACK, C_RED); return &CB; }
    int r = decode->start(CEC_DEC_FT8, mem, sizeof mem, 10);
    dk_log("decodesvc: start %d", r);
    tune();
    return &CB;
}
