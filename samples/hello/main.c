/*
 * hello - the smallest useful Dock package, and a tour of the package features:
 *   - ONE app component with THREE launch entries (three icons in the main menu): "Hello" (id 0), "Counter" (id 1),
 *     "Text" (id 2). dock_main(entry) gets the id and the app behaves differently.
 *   - settings declared in package.json, read with dk_cfg() and editable in System Settings > Apps > Hello
 *   - text input with dk->text_input (the active keyboard package, or the Dock's built-in editor)
 *   - the own data area (a counter that survives power off)
 */
#include "cec_sdk.h"

static int s_entry, s_count;
static char s_text[24];
static cec_input_req_t s_req;

static void draw(void)
{
    char b[48];
    gfx->clear(C_BLACK);
    gfx->status_bar();
    static const char *const TITLE[3] = { "HELLO", "COUNTER", "TEXT" };
    gfx->title(TITLE[s_entry % 3], 0, C_BAR);
    cec_self_t me; dk->self(&me);
    dk_sprintf(b, sizeof b, "%s v%s  entry %d", me.name, me.version, me.entry);
    gfx->line(60, b, FONT16, C_BLACK, C_WHITE);
    char call[16]; dk_cfg_str("call", call, sizeof call);
    dk_sprintf(b, sizeof b, "call %s  level %d  beep %s", call, dk_cfg("level", 0), dk_cfg("beep", 0) ? "on" : "off");
    gfx->line(84, b, FONT12, C_BLACK, C_CYAN);
    if (s_entry == 1) {
        dk_sprintf(b, sizeof b, "%d", s_count);
        gfx->text_c(140, b, FONT24, C_BLACK, C_YELLOW);
        gfx->line(290, "UP/DOWN count  MENU save  EXIT", FONT12, C_BLACK, C_GRAY);
    } else if (s_entry == 2) {
        gfx->line(140, s_text[0] ? s_text : "(empty)", FONT24, C_BLACK, C_YELLOW);
        gfx->line(290, "MENU edit text  EXIT quit", FONT12, C_BLACK, C_GRAY);
    } else {
        gfx->text_c(140, "Hello, Dock!", FONT24, C_BLACK, C_GREEN);
        dk_sprintf(b, sizeof b, "%d modules", dk->mod_count());
        gfx->text_c(176, b, FONT16, C_BLACK, C_WHITE);
        gfx->line(290, "1 System Settings  EXIT quit", FONT12, C_BLACK, C_GRAY);
    }
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (s_entry == 1) {
        if (key == K_UP) s_count++;
        else if (key == K_DOWN) s_count--;
        else if (key == K_MENU) { dk->data_write(0, &s_count, 4); dk_log("saved %d", s_count); }
        draw();
        dk_log("counter=%d", s_count);
    } else if (s_entry == 2 && key == K_MENU) {
        s_req.title = "Your text"; s_req.buf = s_text; s_req.max = sizeof s_text; s_req.flags = 0;
        dk->text_input(&s_req);
    } else if (s_entry == 0 && key == K_1) {
        dk->screen_open(CEC_SCR_APPSET, 0);                    /* the app ends, System Settings > Apps opens */
    }
}

static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev == CEC_AE_INPUT_DONE) dk_log("text %s: %s", arg ? "ok" : "cancel", s_text);
    if (ev == CEC_AE_CFG) dk_log("setting %lu changed", (unsigned long)arg);
    draw();
}

static void on_exit(void) { dk_log("bye"); }

static const cec_app_cb_t CB = { .key = on_key, .exit = on_exit, .event = on_event };

const void *dock_main(int entry)
{
    dk_modules();
    s_entry = entry;
    if (!dk->data_read(0, &s_count, 4) || s_count == -1) s_count = 0;   /* 0xFFFFFFFF = never written */
    dk_sprintf(s_text, sizeof s_text, "abc");
    dk_log("hello entry=%d level=%d", entry, dk_cfg("level", -1));
    draw();
    return &CB;
}
