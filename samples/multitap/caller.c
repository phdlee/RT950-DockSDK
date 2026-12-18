/* caller - an ordinary app that asks the Multitap popup for text: dk->popup(...), then event(CEC_AE_POPUP_DONE) */
#include "cec_sdk.h"

static char s_buf[24] = "CQ";
static cec_popup_req_t s_req;

static void draw(const char *msg)
{
    gfx->clear(C_BLACK);
    gfx->status_bar();
    gfx->title("POPUP CALLER", 0, C_BAR);
    gfx->line(90, "MENU: ask the popup for text", FONT16, C_BLACK, C_WHITE);
    gfx->line(130, s_buf, FONT24, C_BLACK, C_YELLOW);
    gfx->line(170, msg, FONT16, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t k)
{
    if (type != EV_PRESS) return;
    if (k == K_EXIT) { dk->quit(); return; }
    if (k == K_MENU) {
        s_req.buf = s_buf; s_req.max = sizeof s_buf; s_req.arg = 0;
        int r = dk->popup("Multitap", 0, &s_req);
        dk_log("caller: popup %d", r);
        if (r) draw(r == -2 ? "busy" : "Multitap is not installed");
    }
}

static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev == CEC_AE_POPUP_DONE) { dk_log("caller: got '%s' ok=%lu", s_buf, (unsigned long)arg); draw(arg ? "done" : "cancelled"); }
    if (ev == CEC_AE_RESUME) draw("");
}

static const cec_app_cb_t CB = { .key = on_key, .event = on_event };

const void *dock_main(int entry) { dk_modules(); draw(""); return &CB; }
