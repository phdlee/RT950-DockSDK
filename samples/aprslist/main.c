/*
 * aprslist - browse APRS stations heard (cec/aprs.h). Read-only; no TX.
 * UP/DOWN select, EXIT quit.
 */
#include "cec_sdk.h"

static int s_sel;          /* 0 = the station added last, on top */

static void draw(void)
{
    char b[48];
    int n, i;
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("APRS LIST", 0, C_BAR);
    if (!aprs) {
        gfx->line(140, "no aprs module", FONT16, C_BLACK, C_RED);
        return;
    }
    n = aprs->heard_count();
    dk_sprintf(b, sizeof b, "%d heard  state %d", n, aprs->state());
    gfx->line(60, b, FONT12, C_BLACK, C_CYAN);
    if (n <= 0) {
        gfx->line(140, "(empty)", FONT16, C_BLACK, C_GRAY);
        dk_log("aprslist: empty");
    } else {
        if (s_sel >= n) s_sel = n - 1;
        if (s_sel < 0) s_sel = 0;
        for (i = 0; i < 8 && i < n; i++) {
            cec_aprs_st_t st;
            int idx = s_sel - (s_sel < 4 ? s_sel : 4) + i;
            if (idx < 0 || idx >= n) continue;
            if (!aprs->heard(n - 1 - idx, &st)) continue;
            dk_sprintf(b, sizeof b, "%s %s", st.call, st.has_pos ? "pos" : "");
            gfx->line(84 + i * 20, b, FONT16, C_BLACK, idx == s_sel ? C_YELLOW : C_WHITE);
        }
        {
            cec_aprs_st_t st;
            if (aprs->heard(n - 1 - s_sel, &st)) {
                if (st.comment[0]) gfx->line(260, st.comment, FONT12, C_BLACK, C_GRAY);
                dk_log("aprslist: sel=%d call=%s", s_sel, st.call);
            }
        }
    }
    gfx->line(296, "UP/DOWN  EXIT", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (key == K_UP) s_sel--;
    if (key == K_DOWN) s_sel++;
    draw();
}

static const cec_app_cb_t CB = { .key = on_key };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    dk_log("aprslist started");
    draw();
    return &CB;
}
