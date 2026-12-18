/*
 * qsoview - browse the Dock contact log (cec/qso.h). UP/DOWN select.
 */
#include "cec_sdk.h"

static int s_sel;

static const char *mode_name(uint8_t m)
{
    static const char *const N[] = { "FT8", "FT4", "CW", "FM", "AM", "DSB", "FCW", "?" };
    return m < 7 ? N[m] : N[7];
}

static void draw(void)
{
    char b[48];
    int n, i;
    gfx->fill(20, 0, 240, 300, C_BLACK);
    gfx->title("QSO VIEW", 0, C_BAR);
    if (!qsolog) {
        gfx->line(140, "no qsolog (Dock 12-02+)", FONT12, C_BLACK, C_RED);
        return;
    }
    n = qsolog->count();
    dk_sprintf(b, sizeof b, "%d / max %d", n, qsolog->max());
    gfx->line(60, b, FONT12, C_BLACK, C_CYAN);
    if (n <= 0) {
        gfx->line(140, "(empty log)", FONT16, C_BLACK, C_GRAY);
        dk_log("qsoview: empty");
    } else {
        if (s_sel >= n) s_sel = n - 1;
        if (s_sel < 0) s_sel = 0;
        for (i = 0; i < 8 && i < n; i++) {
            cec_qso_t q;
            int idx = (n - 1 - s_sel) - i;   /* newest first on screen */
            if (idx < 0) break;
            if (!qsolog->get(idx, &q)) continue;
            dk_sprintf(b, sizeof b, "%s %s", q.call, mode_name(q.mode));
            gfx->line(84 + i * 20, b, FONT16, C_BLACK, i == 0 ? C_YELLOW : C_WHITE);
        }
        {
            cec_qso_t q;
            if (qsolog->get(n - 1 - s_sel, &q))
                dk_log("qsoview: sel=%d call=%s", s_sel, q.call);
        }
    }
    gfx->line(296, "UP/DOWN  EXIT", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (key == K_UP) s_sel--;                     /* 0 = the newest, on top */
    if (key == K_DOWN) s_sel++;
    draw();
}

static const cec_app_cb_t CB = { .key = on_key };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    dk_log("qsoview started");
    draw();
    return &CB;
}
