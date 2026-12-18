/*
 * hfdecsvc - the Dock's HF decoders (cec/hfdec.h) in the smallest app: one entry per decoder. The app tunes the receiver and lends
 * the memory; the Dock takes the receiver audio in its interrupt, decodes and keeps the text / the picture / the station's clock.
 * Log (tests): "hfdecsvc: start <r> mode <m>", "hfdecsvc: all <the text so far>", "hfdecsvc: st ..." every second.
 */
#include "cec_sdk.h"

#define PIC_W 240
#define PIC_H 120
static uint8_t mem[PIC_W / 2 * PIC_H + 2048] __attribute__((aligned(8)));
static const char *const NAME[4] = { "CW", "RTTY", "WEFAX", "TIME" };
static int mode;
static char all[200]; static int alln;
static uint32_t t_st, t_pic;

static void show_text(void)
{
    int rows = 12, w = 38, n = alln, start = n > rows * w ? n - rows * w : 0;
    char b[40];
    for (int r = 0; r < rows; r++) {
        int k = 0;
        for (; k < w && start < n && all[start] != '\n'; k++) b[k] = all[start++];
        if (start < n && all[start] == '\n') start++;
        b[k] = 0;
        gfx->line(110 + r * 16, b, FONT12, C_BLACK, C_WHITE);
    }
}
static void key(uint8_t type, uint8_t k) { if (type == EV_PRESS && k == K_EXIT) dk->quit(); }
static void tick(void)
{
    char b[64];
    int n = hfdec->text(b, (int)sizeof b - 1);
    if (n > 0) {
        for (int i = 0; i < n; i++) { if (alln >= (int)sizeof all - 1) { memmove(all, all + 50, (size_t)(alln - 50)); alln -= 50; } all[alln++] = b[i]; }
        all[alln] = 0;
        char l[sizeof all]; for (int i = 0; i <= alln; i++) l[i] = all[i] == '\n' ? '|' : all[i];
        dk_log("hfdecsvc: all %s", l);
        if (mode != CEC_HF_WEFAX) show_text();
    }
    uint32_t now = dk->millis();
    if (mode == CEC_HF_WEFAX && now - t_pic > 300u) { t_pic = now; hfdec->draw(56, 0, PIC_W, PIC_H, 0); }
    if (now - t_st > 1000u) {
        t_st = now;
        cec_hf_state_t s; hfdec->state(&s);
        dk_log("hfdecsvc: st sync %u sig %u tone %u speed %u snr %d lvl %d rows %u tv %u %02u:%02u:%02u.%03u %s ph %u",
               s.sync, s.sig, s.tone_hz, s.speed, s.snr_db, s.level_db, s.rows, s.t_valid, s.t_hh, s.t_mm, s.t_ss, s.t_ms, s.station, s.phase);
        dk_sprintf(b, sizeof b, "%s  tone %u  speed %u  snr %d", NAME[mode], s.tone_hz, s.speed, s.snr_db);
        gfx->line(30, b, FONT12, C_BLACK, s.sync ? C_GREEN : C_GRAY);
        if (mode == CEC_HF_TIME && s.t_valid) {
            dk_sprintf(b, sizeof b, "%02u:%02u:%02u UTC %s", s.t_hh, s.t_mm, s.t_ss, s.station);
            gfx->line(60, b, FONT16, C_BLACK, C_YELLOW);
        }
    }
}
static void on_exit(void) { hfdec->stop(); }
static const cec_app_cb_t CB = { .key = key, .tick = tick, .exit = on_exit };

const void *dock_main(int entry)
{
    mode = entry & 3;
    dk_modules();
    gfx->clear(C_BLACK); gfx->status_bar();
    if (!hfdec) { gfx->line(140, "needs the Dock of 2026-11-28", FONT16, C_BLACK, C_RED); return &CB; }
    gfx->title(NAME[mode], "Dock hfdec", C_BAR);
    radio->rx_tune(1810000u, RX_DSB);
    int r = hfdec->start(mode, mem, sizeof mem, PIC_W, PIC_H);
    dk_log("hfdecsvc: start %d mode %d need %lu", r, mode, (unsigned long)hfdec->mem_bytes(mode, PIC_W, PIC_H));
    return &CB;
}
