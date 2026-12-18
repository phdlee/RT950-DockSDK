/*
 * bigread / face.c - SKIN component: the main screen with large, high-contrast type.
 *   - status line (slot, RX / TX, UTC clock, lock, battery %)
 *   - the selected VFO as a big card: name, frequency in 48 px digits, mode / power / step, S-meter
 *   - the two other VFOs as compact rows with 30 px digits (setting "Other VFOs" off: one big card only)
 * Every main-screen part event redraws the piece it concerns; host screens drawn over the main screen (menus, scan)
 * get the Dock's own look (skin->classic).
 */
#include "cec_sdk.h"
#include "assets.h"

static cec_font_t F18, F22, F30, F48;
static uint16_t ACC;                                   /* accent colour (package setting) */
static bool s_others;
#define BG    RGB565(10, 12, 16)
#define CARD  RGB565(26, 30, 38)
#define DIM   RGB565(150, 160, 175)
#define LINE  RGB565(55, 62, 75)

static void settings(void)
{
    static const uint16_t A[3] = { RGB565(66, 153, 225), RGB565(72, 187, 120), RGB565(236, 170, 40) };
    ACC = A[dk_cfg("accent", 0) % 3];
    s_others = dk_cfg("others", 1) != 0;
}

static int tw(const cec_font_t *f, const char *s) { return font->width(f, s); }
static void freq_str(uint32_t f10, char *mhz, char *tail)
{
    dk_sprintf(mhz, 12, "%lu.%03lu", (unsigned long)(f10 / 100000u), (unsigned long)(f10 / 100u % 1000u));
    dk_sprintf(tail, 4, "%02lu", (unsigned long)(f10 % 100u));
}

static void status(void)
{
    cec_radio_info_t r; skin->radio(&r);
    char b[24];
    gfx->canvas_open(0, 240, 0, 28, BG);
    dk_sprintf(b, sizeof b, "%c", 'A' + r.cur);
    gfx->fill(4, 4, 22, 20, ACC);
    font->text(&F18, 5, 9, b, C_WHITE, ACC);
    const char *st = r.tx ? "TX" : r.sq_open ? "RX" : r.scanning ? "SCAN" : "";
    font->text(&F18, 5, 34, st, r.tx ? C_RED : C_GREEN, BG);
    cec_utc_t u;
    if (gps && gps->utc(&u)) { dk_sprintf(b, sizeof b, "%02u:%02uZ", u.hh, u.mm); font->text(&F18, 5, 120 - tw(&F18, b) / 2, b, DIM, BG); }
    dk_sprintf(b, sizeof b, "%s%u%%", r.locked ? "LOCK  " : "", sys ? sys->battery_pct() : 0);
    font->text(&F18, 5, 236 - tw(&F18, b), b, r.locked ? ACC : C_WHITE, BG);
    gfx->hline(27, 0, 240, LINE);
    gfx->canvas_flush();
}

static void meter(int v, int y)
{
    cec_radio_info_t r; skin->radio(&r);
    int lvl = (r.tx && r.tx_vfo == v) ? 10 : (r.rx_vfo == v ? r.s_level : 0);
    gfx->canvas_open(0, 240, y, y + 14, CARD);
    for (int k = 0; k < 10; k++) gfx->fill(y + 2, 14 + k * 22, 18, 10, k < lvl ? (r.tx && r.tx_vfo == v ? C_RED : k < 9 ? ACC : C_YELLOW) : LINE);
    gfx->canvas_flush();
}

/* the selected VFO: y 30 .. 175 in two canvas bands (the canvas holds at most 80 rows) */
static void big(int v)
{
    cec_vfo_info_t i; skin->vfo(v, &i);
    cec_vfo_ex_t x; skin->vfo_ex(v, &x);
    char mhz[12], tail[4], b[32];
    freq_str(i.rx_f10, mhz, tail);
    gfx->canvas_open(0, 240, 30, 106, BG);
    gfx->fill(32, 4, 232, 74, CARD);
    gfx->fill(32, 4, 4, 74, ACC);
    if (i.ch_mode && i.name[0]) dk_sprintf(b, sizeof b, "%c  CH %u  %s", 'A' + v, i.ch + 1, i.name);
    else dk_sprintf(b, sizeof b, "%c  %s", 'A' + v, i.ch_mode ? "CHANNEL" : "VFO");
    font->text(&F22, 36, 16, b, C_WHITE, CARD);
    int w = tw(&F48, mhz);
    font->text(&F48, 58, 14, mhz, C_WHITE, CARD);
    font->text(&F22, 80, 18 + w, tail, DIM, CARD);
    gfx->canvas_flush();
    gfx->canvas_open(0, 240, 106, 176, BG);
    gfx->fill(106, 4, 232, 66, CARD);
    gfx->fill(106, 4, 4, 66, ACC);
    static const char *const PW[3] = { "HIGH", "MID", "LOW" };
    unsigned long st = x.step_f10 / 100u, st10 = x.step_f10 / 10u % 10u;
    dk_sprintf(b, sizeof b, "%s%s  %s  %lu%s%luk", i.mod ? "AM" : "FM", i.narrow ? "N" : "", PW[i.power % 3], st, st10 ? "." : "", st10 ? st10 : 0);
    if (!st10) dk_sprintf(b, sizeof b, "%s%s  %s  %luk", i.mod ? "AM" : "FM", i.narrow ? "N" : "", PW[i.power % 3], st);
    font->text(&F18, 110, 16, b, DIM, CARD);
    if (i.rx_tone_type || i.tx_tone_type) font->text(&F18, 110, 236 - tw(&F18, "TONE"), "TONE", ACC, CARD);
    gfx->canvas_flush();
    meter(v, 140);
}

/* a compact row for another VFO */
static void row(int v, int y)
{
    cec_vfo_info_t i; skin->vfo(v, &i);
    char mhz[12], tail[4], b[20];
    freq_str(i.rx_f10, mhz, tail);
    gfx->canvas_open(0, 240, y, y + 66, BG);
    gfx->fill(y + 2, 4, 232, 62, CARD);
    dk_sprintf(b, sizeof b, "%c", 'A' + v);
    font->text(&F22, y + 8, 14, b, ACC, CARD);
    font->text(&F18, y + 40, 14, i.ch_mode ? "CH" : "VFO", DIM, CARD);
    int w = tw(&F30, mhz);
    font->text(&F30, y + 16, 56, mhz, C_WHITE, CARD);
    font->text(&F18, y + 26, 60 + w, tail, DIM, CARD);
    if (i.ch_mode && i.name[0]) font->text(&F18, y + 44, 56, i.name, DIM, CARD);
    gfx->canvas_flush();
}

static int others(int cur, int k) { int a = (cur + 1) % 3, b = (cur + 2) % 3; return k == 0 ? (a < b ? a : b) : (a < b ? b : a); }

static void all(void)
{
    settings();
    cec_radio_info_t r; skin->radio(&r);
    status();
    gfx->fill(28, 0, 240, 2, BG); gfx->fill(176, 0, 240, 4, BG); gfx->fill(246, 0, 240, 4, BG); gfx->fill(316, 0, 240, 4, BG);   /* the gaps between the bands */
    big(r.cur);
    if (s_others) { row(others(r.cur, 0), 180); row(others(r.cur, 1), 250); }
    else gfx->fill(176, 0, 240, 144, BG);
}

static void slot(int v)
{
    cec_radio_info_t r; skin->radio(&r);
    if (v == r.cur) big(v);
    else if (s_others) row(v, others(r.cur, 0) == v ? 180 : 250);
}

static void draw(const cec_face_ev_t *e)
{
    if (e->screen != CEC_SCR_MAIN || (e->ui_mode != FACE_UI_MAIN && e->ui_mode != FACE_UI_SCAN)) { skin->classic(e); return; }
    switch (e->part) {
    case FACE_ALL: case FACE_PANELS: case FACE_REPEAT: all(); break;
    case FACE_STATUS: case FACE_BATTERY: case FACE_LOCK: status(); break;
    case FACE_VFO: case FACE_PANEL: case FACE_FLAGS: slot(e->vfo); break;
    case FACE_METER: { cec_radio_info_t r; skin->radio(&r); if (e->vfo == r.cur) meter(e->vfo, 140); } break;
    default: break;                                      /* bottom bar, "+NN": not shown in this skin */
    }
}

static uint32_t s_t;
static void tick(void)                                   /* the clock in the status line */
{
    uint32_t t = dk->millis();
    if (t - s_t >= 10000u) { s_t = t; status(); }
}

static const cec_skin_cb_t CB = { .draw = draw, .tick = tick, .screens = 1u << CEC_SCR_MAIN };

const void *dock_main(int entry)
{
    dk_modules();
    bool ok = font && font->open_asset(&F18, ASSET_T18_OFF) && font->open_asset(&F22, ASSET_T22_OFF) &&
              font->open_asset(&F30, ASSET_D30_OFF) && font->open_asset(&F48, ASSET_D48_OFF);
    dk_log("bigread skin fonts %d", ok);
    settings();
    return &CB;
}
