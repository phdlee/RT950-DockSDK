/*
 * sstvdemo - sample of the SSTV module (sdk/include/cec/sstv.h, docs/SSTV.md).
 *   entry 0 "SSTV RX": receives in AUTO mode (VIS) and draws every line as it arrives (320 -> 240 wide, 3/4 high).
 *                      The app keeps no frame buffer: 1920 bytes for the module + one line.
 *                      MENU = drop the picture and hunt again, EXIT = quit.
 *   entry 1 "SSTV TX": sends a test pattern (colour bars + grey ramp) in Robot 36 on the "khz" setting (0 = the selected slot).
 *                      MENU = start / abort, LEFT / RIGHT = mode.
 * Logs (for test.json): "sstv start <mode>", "sstv bars=WYCGMRBK" (the bar colours of line lines/4), "sstv done ...".
 */
#include "cec_sdk.h"

static const cec_sstv_t *sstv;
static uint8_t s_mem[CEC_SSTV_RX_MEM];                 /* RX: 1920, TX: 1280 of it */
static uint16_t s_line[CEC_SSTV_W], s_row[240];
static int s_entry, s_txmode = CEC_SSTV_ROBOT36, s_last = -1;
static cec_sstv_status_t s_st;
static uint32_t s_t;

#define TOP 64
static const uint8_t BARS[8][3] = { {255,255,255},{255,255,0},{0,255,255},{0,255,0},{255,0,255},{255,0,0},{0,0,255},{0,0,0} };

static uint32_t tx_f10(void);

static void mode_name(int m, char *out)
{
    cec_sstv_mode_info_t mi;
    if (sstv->mode_info(m, &mi) == 0) dk_sprintf(out, 12, "%s", mi.name); else dk_sprintf(out, 12, "-");
}

static void draw_status(void)
{
    char b[48], n[12];
    mode_name(s_st.mode, n);
    if (s_entry == 0) {
        static const char *const ST[3] = { "idle", "waiting", "image" };
        dk_sprintf(b, sizeof b, "%s %s  line %d/%d", ST[s_st.state % 3], s_st.mode ? n : "", s_st.line, s_st.lines);
        gfx->line(TOP - 12, b, FONT12, C_BLACK, C_CYAN);
        dk_sprintf(b, sizeof b, "tone %d Hz  pictures %d  dropped %d", s_st.tone_hz, s_st.pictures, s_st.dropped);
        gfx->line(280, b, FONT12, C_BLACK, C_WHITE);
    } else {
        mode_name(s_txmode, n);
        dk_sprintf(b, sizeof b, "%s  %s  line %d", n, s_st.tx_on ? "SENDING" : "ready", s_st.tx_line);
        gfx->line(120, b, FONT16, C_BLACK, s_st.tx_on ? C_RED : C_GREEN);
        uint32_t f = tx_f10() / 100u;
        dk_sprintf(b, sizeof b, "%lu.%03lu MHz", (unsigned long)(f / 1000u), (unsigned long)(f % 1000u));
        gfx->line(150, b, FONT16, C_BLACK, C_WHITE);
    }
}

static void draw(void)
{
    gfx->clear(C_BLACK);
    gfx->status_bar();
    gfx->title(s_entry ? "SSTV TX" : "SSTV RX", 0, C_BAR);
    gfx->line(300, s_entry ? "MENU send/stop  L/R mode  EXIT" : "MENU restart  EXIT quit", FONT12, C_BLACK, C_GRAY);
    draw_status();
}

static void check_bars(int y)
{
    char s[9];
    for (int i = 0; i < 8; i++) {
        uint16_t c = s_line[i * 40 + 20];
        int r = (c >> 11) << 3, g = ((c >> 5) & 63) << 2, b = (c & 31) << 3, best = 0, bd = 1 << 30;
        for (int k = 0; k < 8; k++) {
            int d = (r - BARS[k][0]) * (r - BARS[k][0]) + (g - BARS[k][1]) * (g - BARS[k][1]) + (b - BARS[k][2]) * (b - BARS[k][2]);
            if (d < bd) { bd = d; best = k; }
        }
        s[i] = "WYCGMRBK"[best];
    }
    s[8] = 0;
    dk_log("sstv bars=%s line=%d", s, y);
}

static void rx_tick(void)
{
    int y;
    while ((y = sstv->rx_line(s_line, CEC_SSTV_W)) >= 0) {
        sstv->rx_status(&s_st);
        if (y == s_st.lines / 4) check_bars(y);
        for (int x = 0; x < 240; x++) s_row[x] = s_line[x * 4 / 3];
        gfx->img565(TOP + y * 3 / 4, 0, 240, 1, s_row);
        if (y + 1 == s_st.lines) {
            char n[12]; mode_name(s_st.mode, n);
            dk_log("sstv done %s lines=%d dropped=%d", n, y + 1, s_st.dropped);
        }
    }
    cec_sstv_status_t o = s_st;
    sstv->rx_status(&s_st);
    if (s_st.pictures != o.pictures) {
        char n[12]; mode_name(s_st.mode, n);
        dk_log("sstv start %s vis=%d", n, s_st.vis);
        gfx->fill(TOP, 0, 240, 192, C_BLACK);
    }
}

/* the TX test pattern, line by line (main loop) */
static int pattern(int y, uint16_t *px)
{
    cec_sstv_mode_info_t mi;
    sstv->mode_info(s_txmode, &mi);
    for (int x = 0; x < CEC_SSTV_W; x++) {
        int r, g, b;
        if (y < mi.lines / 2) { r = BARS[x / 40][0]; g = BARS[x / 40][1]; b = BARS[x / 40][2]; }
        else r = g = b = x * 255 / 319;
        px[x] = RGB565(r, g, b);
    }
    return 0;
}

/* TX frequency: the "khz" setting, 0 = the selected slot's TX frequency */
static uint32_t tx_f10(void)
{
    int32_t k = dk_cfg("khz", 0);
    if (k > 0) return (uint32_t)k * 100u;
    cec_vfo_cfg_t c;
    for (int v = 0; v < 3; v++) if (radio->vfo_get(v, &c) == 0 && c.cur) return c.tx_f10;
    return radio->vfo_get(0, &c) == 0 ? c.tx_f10 : 0;
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (!sstv) return;
    if (s_entry == 0) {
        if (key == K_MENU) { sstv->rx_reset(); dk_log("sstv reset"); gfx->fill(TOP, 0, 240, 192, C_BLACK); }
        return;
    }
    if (key == K_MENU) {
        if (sstv->tx_busy()) { sstv->tx_abort(); dk_log("sstv tx abort"); }
        else {
            int r = sstv->tx_begin(s_txmode, s_mem, sizeof s_mem, pattern, tx_f10(), 2);
            dk_log("sstv tx_begin=%d", r);
        }
    } else if (!sstv->tx_busy() && (key == K_LEFT || key == K_RIGHT)) {
        s_txmode += key == K_RIGHT ? 1 : -1;
        if (s_txmode < 1) s_txmode = CEC_SSTV_NMODES - 1;
        if (s_txmode >= CEC_SSTV_NMODES) s_txmode = 1;
    }
    sstv->rx_status(&s_st);
    draw_status();
}

static void on_tick(void)
{
    if (!sstv) return;
    if (s_entry == 0) rx_tick();
    else {
        cec_sstv_status_t o = s_st;
        sstv->rx_status(&s_st);
        if (o.tx_on && !s_st.tx_on) dk_log("sstv tx end");
    }
    uint32_t t = dk->millis();
    if (t - s_t >= 500u) {
        s_t = t;
        if (s_entry == 0) sstv->rx_status(&s_st);
        if (s_st.line / 16 != s_last || s_entry) { s_last = s_st.line / 16; draw_status(); }
    }
}

static void on_event(uint32_t ev, uint32_t arg) { (void)ev; (void)arg; draw(); }
static void on_exit(void) { dk_log("sstv bye"); }

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick, .exit = on_exit, .event = on_event };

const void *dock_main(int entry)
{
    dk_modules();
    s_entry = entry;
    sstv = DK_MOD(cec_sstv_t, CEC_MOD_SSTV, 1);
    if (!sstv) { gfx->clear(C_BLACK); gfx->text_c(150, "no SSTV module", FONT16, C_BLACK, C_RED); dk_log("sstv missing"); return &CB; }
    draw();
    if (entry == 0) {
        int r = sstv->rx_begin(CEC_SSTV_AUTO, s_mem, sizeof s_mem);
        if (audio) audio->speaker(true);
        dk_log("sstv rx_begin=%d", r);
    } else dk_log("sstv tx ready");
    return &CB;
}
