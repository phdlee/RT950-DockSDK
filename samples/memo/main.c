/*
 * Memo (test) - disk0 + 3 setup (2 in System Settings) + every text-entry path:
 *
 *   Keyboard setting (app-only): Built-in | Grid | Multitap
 *     Built-in / Grid -> dk->text_input  (Grid needs "Grid Keyboard" activated in Apps)
 *     Multitap        -> dk->popup("Multitap")  (Multitap.cpk installed)
 *
 * An app cannot activate an input package with dk->launch (that ends the app).
 * Activate Grid Keyboard from Apps / docktest {"activate":"Grid Keyboard"} before EDIT.
 */
#include "cec_sdk.h"

#define MEMO_MAX 96
#define KBD_BUILTIN  0
#define KBD_GRID     1
#define KBD_MULTITAP 2

static char s_text[MEMO_MAX];
static cec_input_req_t s_req;
static cec_popup_req_t s_pop;
static char s_status[44];

static int s_upper, s_autosave, s_kbd;
static int s_focus;     /* 0..2 setup, 3 action */
static int s_act;       /* 0 Edit, 1 Save, 2 Load */

static const char *const ACT[3] = { "EDIT", "SAVE", "LOAD" };
static const char *const KBD_LAB[3] = { "Built-in", "Grid", "Multitap" };

static void set_status(const char *s)
{
    int i;
    for (i = 0; i < (int)sizeof s_status - 1 && s[i]; i++) s_status[i] = s[i];
    s_status[i] = 0;
}

static void load_cfg(void)
{
    s_upper = dk_cfg("upper", 0) != 0;
    s_autosave = dk_cfg("autosave", 0) != 0;
    s_kbd = (int)dk_cfg("kbd", 0);
    if (s_kbd < 0) s_kbd = 0;
    if (s_kbd > 2) s_kbd = 2;
}

static void cfg_put(const char *key, int v)
{
    int i = dk->cfg_find(key);
    if (i >= 0) dk->cfg_set(i, v);
}

static void draw(void)
{
    char b[52], val[14];
    int i, y;
    const char *lab[3] = { "Uppercase", "Auto-save", "Keyboard" };
    const char *sys;

    gfx->clear(C_BLACK);
    gfx->status_bar();
    gfx->title("MEMO", KBD_LAB[s_kbd], C_BAR);

    gfx->line(52, "disk0: memo.txt", FONT12, C_BLACK, C_GRAY);
    gfx->line(68, s_text[0] ? s_text : "(empty)", FONT16, C_BLACK, C_YELLOW);
    if (s_text[22]) {
        char t[40];
        for (i = 0; i < 36 && s_text[22 + i]; i++) t[i] = s_text[22 + i];
        t[i] = 0;
        gfx->line(88, t, FONT12, C_BLACK, C_YELLOW);
    }

    gfx->line(108, "SETUP  (* = System Settings)", FONT12, C_BLACK, C_CYAN);
    for (i = 0; i < 3; i++) {
        uint16_t bg = (s_focus == i) ? RGB565(40, 80, 100) : C_BLACK;
        uint16_t fg = (s_focus == i) ? C_YELLOW : C_WHITE;
        y = 124 + i * 20;
        if (s_focus == i) gfx->fill(y - 2, 4, 232, 18, bg);
        if (i == 0) dk_sprintf(val, sizeof val, "%s", s_upper ? "ON" : "off");
        else if (i == 1) dk_sprintf(val, sizeof val, "%s", s_autosave ? "ON" : "off");
        else if (s_kbd == 0) dk_sprintf(val, sizeof val, "Built-in");
        else if (s_kbd == 1) dk_sprintf(val, sizeof val, "Grid");
        else dk_sprintf(val, sizeof val, "Multitap");
        sys = (i < 2) ? " *" : "  ";
        dk_sprintf(b, sizeof b, "%c %-9s %s%s", (s_focus == i) ? '>' : ' ', lab[i], val, sys);
        gfx->line(y, b, FONT16, bg, fg);
    }

    y = 200;
    if (s_focus == 3) gfx->fill(y - 4, 4, 232, 36, RGB565(40, 80, 100));
    for (i = 0; i < 3; i++) {
        uint16_t fg = (s_focus == 3 && i == s_act) ? C_BLACK : C_WHITE;
        uint16_t bg = (s_focus == 3 && i == s_act) ? C_CYAN : C_DKGRAY;
        int x = 12 + i * 76;
        gfx->fill(y, x, 70, 28, bg);
        gfx->text(y + 6, x + 12, ACT[i], FONT16, bg, fg);
    }

    gfx->line(248, s_status[0] ? s_status : "U/D focus  L/R change  MENU", FONT12, C_BLACK, C_GRAY);
    if (s_kbd == KBD_GRID)
        gfx->line(272, "Grid: activate in Apps first", FONT12, C_BLACK, C_ORANGE);
    else if (s_kbd == KBD_MULTITAP)
        gfx->line(272, "EDIT -> Multitap popup", FONT12, C_BLACK, C_CYAN);
    else
        gfx->line(272, "EDIT -> Dock built-in editor", FONT12, C_BLACK, C_GRAY);
    gfx->line(292, "1 AppSet  install Grid+Multitap", FONT12, C_BLACK, C_DKGRAY);
}

static int memo_save(void)
{
    uint16_t id;
    int n;
    if (!disk) { set_status("no disk module"); return -1; }
    id = disk->find_name("memo.txt", 0);
    if (id) disk->remove(id);
    n = 0;
    while (s_text[n]) n++;
    if (!disk->create(CEC_TMP_APP, 0, 0, "memo.txt", 0)) {
        set_status("create fail");
        dk_log("memo: save fail");
        return -1;
    }
    if (n && !disk->append(s_text, (uint32_t)n)) {
        disk->close();
        set_status("append fail");
        return -1;
    }
    disk->close();
    set_status("saved");
    dk_log("memo: saved %d B", n);
    return 0;
}

static int memo_load(void)
{
    uint16_t id;
    int n;
    if (!disk) { set_status("no disk module"); return -1; }
    id = disk->find_name("memo.txt", 0);
    if (!id) {
        s_text[0] = 0;
        set_status("file missing");
        dk_log("memo: load miss");
        return -1;
    }
    n = disk->read(id, 0, s_text, MEMO_MAX - 1);
    if (n < 0) n = 0;
    s_text[n] = 0;
    set_status("loaded");
    dk_log("memo: loaded %d B", n);
    return 0;
}

static void do_edit(void)
{
    int r;
    if (s_kbd == KBD_MULTITAP) {
        s_pop.arg = 0;
        s_pop.buf = s_text;
        s_pop.max = MEMO_MAX;
        s_pop.flags = 0;
        s_pop.result = 0;
        set_status("Multitap...");
        r = dk->popup("Multitap", 0, &s_pop);
        dk_log("memo: edit multitap popup=%d", r);
        if (r == -1) set_status("need Multitap cpk");
        else if (r == -2) set_status("popup busy");
        return;
    }
    s_req.title = "Memo text";
    s_req.buf = s_text;
    s_req.max = MEMO_MAX;
    s_req.flags = s_upper ? CEC_TI_UPPER : 0;
    set_status(s_kbd == KBD_GRID ? "Grid text_input..." : "Built-in...");
    dk_log("memo: edit text_input kbd=%d upper=%d", s_kbd, s_upper);
    dk->text_input(&s_req);
}

static void run_action(void)
{
    if (s_act == 0) do_edit();
    else if (s_act == 1) memo_save();
    else memo_load();
}

static void change_setup(int dir)
{
    if (s_focus == 0) {
        s_upper = !s_upper;
        cfg_put("upper", s_upper);
        dk_log("memo: upper=%d", s_upper);
        set_status(s_upper ? "Uppercase ON *" : "Uppercase off *");
    } else if (s_focus == 1) {
        s_autosave = !s_autosave;
        cfg_put("autosave", s_autosave);
        dk_log("memo: autosave=%d", s_autosave);
        set_status(s_autosave ? "Auto-save ON *" : "Auto-save off *");
    } else if (s_focus == 2) {
        s_kbd = (s_kbd + (dir >= 0 ? 1 : 2)) % 3;
        cfg_put("kbd", s_kbd);
        dk_log("memo: kbd=%d %s", s_kbd, KBD_LAB[s_kbd]);
        set_status(KBD_LAB[s_kbd]);
    }
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (key == K_UP) { s_focus = (s_focus + 3) % 4; draw(); return; }
    if (key == K_DOWN) { s_focus = (s_focus + 1) % 4; draw(); return; }
    if (key == K_LEFT) {
        if (s_focus < 3) change_setup(-1);
        else s_act = (s_act + 2) % 3;
        draw();
        return;
    }
    if (key == K_RIGHT) {
        if (s_focus < 3) change_setup(1);
        else s_act = (s_act + 1) % 3;
        draw();
        return;
    }
    if (key == K_MENU || key == K_PTT) {
        if (s_focus < 3) change_setup(1);
        else run_action();
        draw();
        return;
    }
    if (key == K_1) { dk->screen_open(CEC_SCR_APPSET, 0); return; }
}

static void on_event(uint32_t ev, uint32_t arg)
{
    if (ev == CEC_AE_INPUT_DONE) {
        if (arg) {
            set_status("edited (text_input)");
            dk_log("memo: text ok");
            if (s_autosave) memo_save();
        } else {
            set_status("edit cancelled");
            dk_log("memo: text cancel");
        }
    }
    if (ev == CEC_AE_POPUP_DONE) {
        if (arg) {
            set_status("edited (Multitap)");
            dk_log("memo: popup ok");
            if (s_autosave) memo_save();
        } else {
            set_status("popup cancelled");
            dk_log("memo: popup cancel");
        }
    }
    if (ev == CEC_AE_CFG) {
        load_cfg();
        dk_log("memo: cfg upper=%d autosave=%d kbd=%d", s_upper, s_autosave, s_kbd);
    }
    draw();
}

static void on_exit(void) { dk_log("memo: stop"); }

static const cec_app_cb_t CB = { .key = on_key, .event = on_event, .exit = on_exit };

const void *dock_main(int entry)
{
    (void)entry;
    dk_modules();
    load_cfg();
    s_focus = 0;
    s_act = 0;
    s_text[0] = 'H'; s_text[1] = 'i'; s_text[2] = 0;
    set_status("kbd Built-in / Grid / Multitap");
    dk_log("memo: start upper=%d autosave=%d kbd=%d", s_upper, s_autosave, s_kbd);
    draw();
    return &CB;
}
