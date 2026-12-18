"""
newpkg.py - create a new Dock package folder from a template (it builds and passes its test right away).

    python -I sdk/tools/newpkg.py <folder> <Name> [--kind app|skin|resident|input|popup] [--entries 1]

    python -I sdk/tools/newpkg.py samples/mytool "My Tool"
    python -I sdk/tools/newpkg.py samples/nightskin "Night Skin" --kind skin

Creates <folder>/main.c, package.json, Makefile, icon.txt, test.json, manual.json (docs/APP_MANUAL.md). Build: make (in the folder); test:
python -I sdk/tools/docktest.py <folder>/test.json
"""
import argparse, json, os, re, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

HERE = os.path.dirname(os.path.abspath(__file__))
SDK = os.path.dirname(HERE)
ROOT = os.path.dirname(SDK)

MAIN = {
"app": r'''/* {name} - a Dock app (see docs/SDK_GUIDE.md and docs/API_REFERENCE.md) */
#include "cec_sdk.h"

static int s_entry, s_count;

static void draw(void)
{
    char b[40];
    gfx->fill(20, 0, 240, 300, C_BLACK);              /* "size": "standard": rows 0..19 are the Dock's status bar */
    gfx->title("{upper}", 0, C_BAR);                  /* y 28..51 */
    dk_sprintf(b, sizeof b, "entry %d  count %d", s_entry, s_count);
    gfx->text_c(150, b, FONT16, C_BLACK, C_WHITE);
    gfx->line(296, "UP/DOWN count   EXIT quit", FONT12, C_BLACK, C_GRAY);
}

static void on_key(uint8_t type, uint8_t key)
{
    if (type != EV_PRESS && type != EV_REPEAT) return;
    if (key == K_EXIT) { dk->quit(); return; }
    if (key == K_UP) s_count++;
    if (key == K_DOWN) s_count--;
    dk_log("count=%d", s_count);
    draw();
}

static void on_tick(void) { }                         /* called often from the main loop: keep it short */

static const cec_app_cb_t CB = { .key = on_key, .tick = on_tick };

const void *dock_main(int entry)
{
    dk_modules();
    s_entry = entry;
    dk_log("{name} started, entry %d", entry);
    draw();
    return &CB;
}
''',
"skin": r'''/* {name} - a Dock skin: draws parts of the Dock's main screen (docs/SCREENS.md). Unhandled parts: skin->classic(e) */
#include "cec_sdk.h"

static void panel(int v)
{
    cec_vfo_info_t i; skin->vfo(v, &i);
    char b[16];
    dk_sprintf(b, sizeof b, "%lu.%03lu", (unsigned long)(i.rx_f10 / 100000u), (unsigned long)(i.rx_f10 / 100u % 1000u));
    int y = 0x31 + 0x59 * v;                          /* the panel row of slot v on the classic screen */
    gfx->canvas_open(38, 240, y, y + 36, C_BLACK);
    gfx->text(y + 6, 50, b, FONT24, C_BLACK, i.selected ? C_YELLOW : C_WHITE);
    gfx->canvas_flush();
}

static void draw(const cec_face_ev_t *e)
{
    bool main = e->screen == CEC_SCR_MAIN && e->ui_mode == FACE_UI_MAIN;
    if (main && e->part == FACE_PANEL) { panel(e->vfo); return; }
    skin->classic(e);                                 /* the Dock's own look for everything else */
    if (main && e->part == FACE_VFO) panel(e->vfo);
    if (main && (e->part == FACE_ALL || e->part == FACE_PANELS)) for (int v = 0; v < 3; v++) panel(v);
}

static const cec_skin_cb_t CB = { .draw = draw, .screens = 1u << CEC_SCR_MAIN };

const void *dock_main(int entry) { dk_modules(); dk_log("{name} skin on"); return &CB; }
''',
"resident": r'''/* {name} - a Dock resident: runs in the background next to every app (tick, hotkeys, receiver audio tap, ctl) */
#include "cec_sdk.h"

static uint32_t s_t, s_n;

static void tick(void)
{
    uint32_t t = dk->millis();
    if (t - s_t < 10000u) return;
    s_t = t;
    dk_log("{name} alive %lu", (unsigned long)++s_n);
}
static bool key(uint8_t k, uint8_t type) { if (k == K_9 && type == EV_LONG) { dk_log("{name} hotkey"); return true; } return false; }
static uint32_t ctl(uint32_t cmd, uint32_t arg) { return cmd == 0 ? CEC_FOURCC('D', 'E', 'M', 'O') : s_n; }
static void on_exit(void) { dk->tray_set(0, 0); }

static const cec_res_cb_t CB = { .tick = tick, .key = key, .ctl = ctl, .exit = on_exit };

const void *dock_main(int entry) { dk_modules(); dk->tray_set(C_GREEN, 0); dk_log("{name} on"); return &CB; }
''',
"input": r'''/* {name} - a Dock keyboard: runs when an app calls dk->text_input (docs/KEYBOARD.md) */
#include "cec_sdk.h"

static const cec_input_req_t *s_r;
static char s_buf[66];
static int s_len;

static void draw(void)
{
    gfx->fill(200, 0, 240, 120, C_DKGRAY);
    gfx->line(204, s_r->title ? s_r->title : "Text", FONT16, C_DKGRAY, C_YELLOW);
    gfx->line(230, s_buf, FONT16, C_DKGRAY, C_WHITE);
    gfx->line(300, "0-9 type  * del  MENU ok  EXIT cancel", FONT12, C_DKGRAY, C_GRAY);
}
static void begin(const cec_input_req_t *r)
{
    s_r = r; s_len = 0;
    while (r->buf[s_len] && s_len < r->max - 1 && s_len < (int)sizeof s_buf - 1) { s_buf[s_len] = r->buf[s_len]; s_len++; }
    s_buf[s_len] = 0;
    draw();
}
static int key(uint8_t type, uint8_t k)
{
    if (type != EV_PRESS) return 0;
    int d = keys->digit(k);
    if (d >= 0 && s_len < s_r->max - 1) { s_buf[s_len++] = (char)('0' + d); s_buf[s_len] = 0; }
    else if (k == K_STAR && s_len) s_buf[--s_len] = 0;
    else if (k == K_MENU) { for (int i = 0; i <= s_len; i++) ((char *)s_r->buf)[i] = s_buf[i]; return 1; }
    else if (k == K_EXIT) return -1;
    draw();
    return 0;
}
static const cec_input_cb_t CB = { .begin = begin, .key = key };

const void *dock_main(int entry) { dk_modules(); dk_log("{name} keyboard on"); return &CB; }
''',
"popup": r'''/* {name} - a Dock popup: drawn over the current screen (docs/POPUP.md). Menu icon, hotkey # on the main screen, or dk->popup */
#include "cec_sdk.h"

static cec_popup_req_t *s_r;
static int s_n;

static void draw(void)
{
    char b[32];
    gfx->fill(200, 20, 200, 90, C_DKGRAY);
    gfx->text(208, 30, "{name}", FONT16, C_DKGRAY, C_YELLOW);
    dk_sprintf(b, sizeof b, "value %d", s_n);
    gfx->text(236, 30, b, FONT24, C_DKGRAY, C_WHITE);
    gfx->text(272, 30, "UP/DN  MENU ok  EXIT", FONT12, C_DKGRAY, C_GRAY);
}
static void begin(cec_popup_req_t *r) { s_r = r; s_n = (int)r->arg; dk_log("{name} open"); draw(); }
static int key(uint8_t type, uint8_t k)
{
    if (type != EV_PRESS && type != EV_REPEAT) return 0;
    if (k == K_EXIT) return -1;
    if (k == K_MENU) { s_r->result = s_n; dk_log("{name} done %d", s_n); return 1; }
    if (k == K_UP) s_n++;
    if (k == K_DOWN) s_n--;
    draw();
    return 0;
}
static const cec_popup_cb_t CB = { .begin = begin, .key = key };

const void *dock_main(int entry) { dk_modules(); return &CB; }
''',
}

TEST = {
"app": [{"install": "build/{pkg}.cpk"}, {"run": "{name}", "entry": 0, "seconds": 2}, {"expect_running": True}, {"expect_log": "{name} started, entry 0"},
        {"press": "UP", "times": 2}, {"expect_log": "count=2"}, {"screenshot": "build/shots/main.png"}, {"press": "EXIT"}, {"wait": 0.5},
        {"expect_running": False}],
"skin": [{"install": "build/{pkg}.cpk"}, {"activate": "{name}", "seconds": 2}, {"expect_log": "{name} skin on"}, {"wait": 1},
         {"screenshot": "build/shots/main.png"}, {"off": "skin"}],
"resident": [{"install": "build/{pkg}.cpk"}, {"activate": "{name}", "seconds": 1}, {"expect_log": "{name} on"}, {"wait_log": "{name} alive 1", "timeout": 12},
             {"hold": "9", "seconds": 1.5}, {"expect_log": "{name} hotkey"}],
"popup": [{"install": "build/{pkg}.cpk"}, {"run": "{name}", "entry": 0, "seconds": 1}, {"expect_log": "{name} open"},
          {"press": "UP", "times": 2}, {"screenshot": "build/shots/popup.png"}, {"press": "MENU"}, {"wait": 0.5}, {"expect_log": "{name} done 2"}],
"input": [{"install": "build/{pkg}.cpk"}, {"activate": "{name}", "seconds": 1}, {"expect_log": "{name} keyboard on"}],
}


def short_path(p):
    """the 8.3 name of an existing Windows path (no spaces), or p"""
    try:
        import ctypes
        b = ctypes.create_unicode_buffer(1024)
        return b.value if ctypes.windll.kernel32.GetShortPathNameW(p, b, 1024) else p
    except (AttributeError, OSError): return p


def main():
    ap = argparse.ArgumentParser(description="create a Dock package from a template")
    ap.add_argument("folder"); ap.add_argument("name")
    ap.add_argument("--kind", default="app", choices=["app", "skin", "resident", "input", "popup"])
    a = ap.parse_args()
    d = os.path.abspath(a.folder)
    mk = os.path.join(SDK, "dock.mk")
    try: rel = os.path.relpath(mk, d)
    except ValueError: rel = mk                                    # another drive: absolute path
    if " " in rel: rel = short_path(mk)                            # make cannot include a path with spaces
    if " " in rel: sys.exit(f"the kit is in a folder with a space ({ROOT}): GNU make cannot use it - move the kit, e.g. to C:/CECDockSDK")
    if os.path.exists(os.path.join(d, "package.json")): sys.exit(f"{d} already has a package")
    os.makedirs(d, exist_ok=True)
    pkg = re.sub(r"[^a-z0-9]", "", a.name.lower())[:20] or "pkg"
    name = a.name[:15]
    sub = lambda t: t.replace("{name}", name).replace("{upper}", name.upper()).replace("{pkg}", pkg)
    open(os.path.join(d, "main.c"), "w", encoding="utf-8", newline="\n").write(sub(MAIN[a.kind]))
    rel = rel.replace("\\", "/")
    open(os.path.join(d, "Makefile"), "w", encoding="utf-8", newline="\n").write(
        f"PKG       := {pkg}\nCOMPS     := main\nmain_KIND := {a.kind}\nmain_SRCS := main.c\ninclude {rel}\n")
    cat = {"app": ["utility"], "skin": ["skin"], "resident": ["system"], "input": ["input"], "popup": ["utility"]}[a.kind]
    pj = {"name": name, "version": "1.0", "author": "", "desc": f"{name} ({a.kind})", "kind": a.kind,
          "categories": cat,
          "description": f"TODO: what {name} does, for whom and how to use it (keys, settings). Required, 40..1000 bytes: the app store and AI assistants read it.",
          "icon": "icon.txt", "icon_fg": "#FFFFFF", "icon_bg": "#2B6CB0",
          "components": [{"kind": a.kind, "bin": "build/main.bin"}],
          "entries": [{"name": name, "comp": 0, "id": 0, "menu": True if a.kind in ("app", "popup") else "advanced"}]}
    if a.kind == "app": pj["entries"][0]["size"] = "standard"            # the Dock's status bar on top, the app below y 20
    if a.kind == "popup": pj["entries"][0]["hotkey"] = "#"
    json.dump(pj, open(os.path.join(d, "package.json"), "w", encoding="utf-8"), indent=2)
    icon = ["." * 32] * 6 + ["......" + "#" * 20 + "......"] * 20 + ["." * 32] * 6
    open(os.path.join(d, "icon.txt"), "w", newline="\n").write("\n".join(icon) + "\n")
    json.dump(json.loads(sub(json.dumps(TEST[a.kind]))), open(os.path.join(d, "test.json"), "w", encoding="utf-8"), indent=1)
    import mkmanual                                          # work14: the app's manual (docs/APP_MANUAL.md), required
    mm = dict(mkmanual.TEMPLATE); mm["summary"] = f"{name}: what it is for (one or two sentences)."
    json.dump(mm, open(os.path.join(d, "manual.json"), "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    print(f"created {d}: main.c package.json Makefile icon.txt test.json manual.json  ({a.kind}, package '{name}', build/{pkg}.cpk)")


if __name__ == "__main__":
    main()
