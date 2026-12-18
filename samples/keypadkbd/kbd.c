/*
 * keypadkbd - an INPUT package (keyboard): when any app calls dk->text_input, the Dock hands the keys and the lower
 * screen to the active keyboard package instead of its built-in multi-tap editor.
 *
 * This one is a "letter grid" keyboard: the encoder / LEFT RIGHT UP DOWN move a cursor over a 10 x 4 grid of characters,
 * MENU types the selected one, * deletes, # finishes, EXIT cancels. Other keyboards (T9, two-key matrix, sticky modifiers)
 * are written the same way: begin / key / tick / exit.
 */
#include "cec_sdk.h"

static const char GRID[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-/. ";
#define COLS 10
#define ROWS 4
static const cec_input_req_t *s_r;
static char s_buf[66];
static int s_len, s_sel;

static void draw(void)
{
    gfx->fill(170, 0, 240, 150, C_BLACK);
    gfx->line(172, s_r->title ? s_r->title : "Text", FONT16, C_BLACK, C_YELLOW);
    gfx->fill(192, 4, 232, 24, C_BAR);
    gfx->text(196, 8, s_buf, FONT16, C_BAR, C_WHITE);
    for (int i = 0; i < COLS * ROWS; i++) {
        int x = 6 + (i % COLS) * 23, y = 222 + (i / COLS) * 22;
        uint16_t bg = i == s_sel ? C_CYAN : C_DKGRAY;
        char c[2] = { GRID[i] == ' ' ? '_' : GRID[i], 0 };
        gfx->fill(y, x, 21, 20, bg);
        gfx->text(y + 2, x + 6, c, FONT16, bg, i == s_sel ? C_BLACK : C_WHITE);
    }
    gfx->line(308, "MENU type * del # done EXIT cancel", FONT12, C_BLACK, C_GRAY);
}

static void begin(const cec_input_req_t *r)
{
    s_r = r;
    int n = 0;
    while (r->buf[n] && n < (int)sizeof s_buf - 1 && n < r->max - 1) { s_buf[n] = r->buf[n]; n++; }
    s_buf[n] = 0; s_len = n; s_sel = 0;
    dk_log("kbd begin");
    draw();
}

static int key(uint8_t type, uint8_t k)
{
    if (type == EV_ENC) { s_sel = (s_sel + (k == K_ENC_CW ? 1 : COLS * ROWS - 1)) % (COLS * ROWS); draw(); return 0; }
    if (type != EV_PRESS && type != EV_REPEAT) return 0;
    switch (k) {
    case K_LEFT: s_sel = (s_sel + COLS * ROWS - 1) % (COLS * ROWS); break;
    case K_RIGHT: s_sel = (s_sel + 1) % (COLS * ROWS); break;
    case K_UP: s_sel = (s_sel + COLS * ROWS - COLS) % (COLS * ROWS); break;
    case K_DOWN: s_sel = (s_sel + COLS) % (COLS * ROWS); break;
    case K_MENU: if (s_len < s_r->max - 1 && s_len < (int)sizeof s_buf - 1) { s_buf[s_len++] = GRID[s_sel]; s_buf[s_len] = 0; } break;
    case K_STAR: if (s_len) s_buf[--s_len] = 0; break;
    case K_HASH: {
        cec_input_req_t *r = (cec_input_req_t *)s_r;
        for (int i = 0; i <= s_len; i++) r->buf[i] = s_buf[i];
        dk_log("kbd done %s", s_buf);
        return 1;
    }
    case K_EXIT: dk_log("kbd cancel"); return -1;
    default: return 0;
    }
    draw();
    return 0;
}

static const cec_input_cb_t CB = { .begin = begin, .key = key };

const void *dock_main(int entry) { dk_modules(); dk_log("kbd on"); return &CB; }
