/*
 * bigread / menu.c - APP component: a large-font main menu (entry id 0, replaces the Dock main menu while Big Read is the
 * active skin) and a large-font browser of the radio's own settings (entry id 1, "Big Setup"; also item 1 of the menu).
 * The settings are the Dock's System Settings tree (sys->cfg_info / cfg_label / cfg_set): the same values the stock menu
 * changes. 7 rows of 32 px, 22 px type; MENU = open / next option, LEFT / RIGHT = previous / next option, EXIT = back.
 */
#include "cec_sdk.h"
#include "assets.h"

static cec_font_t F18, F22;
#define BG    RGB565(10, 12, 16)
#define CARD  RGB565(26, 30, 38)
#define DIM   RGB565(150, 160, 175)
static uint16_t ACC;
#define ROWS 7

static int s_entry;
static int s_mode;                                       /* 0 main menu, 1 settings */
static int s_sel, s_top;
static uint8_t s_path[6]; static int s_depth;
static uint8_t s_sel_stack[6];

typedef struct { const char *name; int screen; } item_t;
static const item_t MENU[] = {
    { "Settings", -1 }, { "Radio", CEC_SCR_RADIO }, { "Spectrum", CEC_SCR_SPECTRUM }, { "Apps", CEC_SCR_APPS },
    { "App settings", CEC_SCR_APPSET }, { "System menu", CEC_SCR_MENU }, { "Dock icons", CEC_SCR_LAUNCHER }, { "Freq counter", CEC_SCR_SEARCH },
};
#define NMENU (int)(sizeof MENU / sizeof MENU[0])

static int count(void)
{
    if (s_mode == 0) return NMENU;
    cec_cfg_t c; return sys->cfg_info(s_path, s_depth, &c) == 0 ? c.n : 0;
}
static bool child(int i, cec_cfg_t *c) { s_path[s_depth] = (uint8_t)i; return sys->cfg_info(s_path, s_depth + 1, c) == 0; }

static void header(void)
{
    char t[32];
    if (s_mode == 0) dk_sprintf(t, sizeof t, "Menu");
    else { cec_cfg_t c; if (sys->cfg_info(s_path, s_depth, &c)) c.name[0] = 0; dk_sprintf(t, sizeof t, "%s", s_depth ? c.name : "Settings"); }
    gfx->canvas_open(0, 240, 0, 34, BG);
    gfx->fill(0, 0, 240, 34, CARD);
    gfx->fill(30, 0, 240, 4, ACC);
    font->text(&F22, 5, 10, t, C_WHITE, CARD);
    gfx->canvas_flush();
}

static void row(int k)
{
    int i = s_top + k, y = 38 + k * 34, n = count();
    bool sel = i == s_sel;
    uint16_t bg = sel ? ACC : BG;
    gfx->canvas_open(0, 240, y, y + 32, BG);
    if (i < n) {
        gfx->fill(y, 4, 232, 32, sel ? ACC : CARD);
        char nm[28], val[26]; val[0] = 0;
        if (s_mode == 0) dk_sprintf(nm, sizeof nm, "%s", MENU[i].name);
        else {
            cec_cfg_t c;
            if (!child(i, &c)) { nm[0] = '?'; nm[1] = 0; }
            else {
                const char *p = c.name; while (*p == ' ') p++;
                dk_sprintf(nm, sizeof nm, "%s", p);
                if (c.type == CEC_CFG_OPT) dk_sprintf(val, sizeof val, "%s", c.label);
                else if (c.type == CEC_CFG_SUB) dk_sprintf(val, sizeof val, ">");
            }
        }
        bg = sel ? ACC : CARD;
        font->text(&F22, y + 5, 14, nm, C_WHITE, bg);
        if (val[0]) font->text(&F18, y + 8, 228 - font->width(&F18, val), val, sel ? C_WHITE : DIM, bg);
    }
    gfx->canvas_flush();
}

static void draw(void)
{
    int n = count();
    if (s_sel >= n) s_sel = n ? n - 1 : 0;
    if (s_sel < s_top) s_top = s_sel;
    if (s_sel >= s_top + ROWS) s_top = s_sel - ROWS + 1;
    header();
    for (int k = 0; k < ROWS; k++) row(k);
    gfx->canvas_open(0, 240, 278, 320, BG);
    font->text(&F18, 290, 10, s_mode ? "MENU open/next  EXIT back" : "MENU open  EXIT close", DIM, BG);
    gfx->canvas_flush();
}

static void step_opt(int d)
{
    cec_cfg_t c;
    if (!child(s_sel, &c) || c.type != CEC_CFG_OPT || !c.n) return;
    int r = sys->cfg_set(s_path, s_depth + 1, (c.cur + c.n + d) % c.n);
    dk_log("cfg %s -> %d (%d)", c.name, (c.cur + c.n + d) % c.n, r);
}

static void key(uint8_t type, uint8_t k)
{
    if (type == EV_ENC) k = (k == K_ENC_CW) ? K_DOWN : K_UP, type = EV_PRESS;
    if (type != EV_PRESS && type != EV_REPEAT) return;
    int n = count();
    switch (k) {
    case K_UP: if (n) s_sel = (s_sel + n - 1) % n; break;
    case K_DOWN: if (n) s_sel = (s_sel + 1) % n; break;
    case K_EXIT:
        if (s_mode == 1 && s_depth > 0) { s_depth--; s_sel = s_sel_stack[s_depth]; s_top = 0; break; }
        if (s_mode == 1 && s_entry == 0) { s_mode = 0; s_sel = 0; s_top = 0; break; }   /* opened from the menu: back to it */
        dk->quit(); return;
    case K_LEFT: if (s_mode == 1) step_opt(-1); break;
    case K_RIGHT: if (s_mode == 1) step_opt(1); break;
    case K_MENU:
        if (s_mode == 0) {
            if (MENU[s_sel].screen < 0) { s_mode = 1; s_depth = 0; s_sel = 0; s_top = 0; break; }
            dk_log("bigmenu -> screen %d", MENU[s_sel].screen);
            dk->screen_open(MENU[s_sel].screen, 0);
            return;
        } else {
            cec_cfg_t c;
            if (!child(s_sel, &c)) break;
            if (c.type == CEC_CFG_SUB && s_depth < 5) { s_sel_stack[s_depth] = (uint8_t)s_sel; s_path[s_depth] = (uint8_t)s_sel; s_depth++; s_sel = 0; s_top = 0; }
            else if (c.type == CEC_CFG_OPT) step_opt(1);
        }
        break;
    default: return;
    }
    draw();
}

static const cec_app_cb_t CB = { .key = key };

const void *dock_main(int entry)
{
    dk_modules();
    static const uint16_t A[3] = { RGB565(66, 153, 225), RGB565(72, 187, 120), RGB565(236, 170, 40) };
    ACC = A[dk_cfg("accent", 0) % 3];
    font->open_asset(&F18, ASSET_T18_OFF); font->open_asset(&F22, ASSET_T22_OFF);
    s_entry = entry; s_mode = entry == 1 ? 1 : 0;
    gfx->clear(BG);
    dk_log("bigmenu entry %d", entry);
    draw();
    return &CB;
}
