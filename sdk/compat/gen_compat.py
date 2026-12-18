"""
gen_compat.py - generates the CEC App Store compatibility kit for the Dock from the old ABI (old_cec_app.h.txt = cec_app.h v17
of CECRT950ProNew / CECAppStore):
  cec_app.h     what an old app includes: the Dock SDK + the old cec_api_t / cec_face_api_t layouts + the old macros
  compat_api.c  a const cec_api_t in flash whose members call the Dock modules (one small wrapper per member)
Run it again only when the old header or the mapping below changes:  python -I gen_compat.py
"""
import os, re
HERE = os.path.dirname(os.path.abspath(__file__))
old = open(os.path.join(HERE, "old_cec_app.h.txt"), encoding="utf-8").read()

# ---- the old cec_api_t members ----
body = old[old.index("typedef struct cec_api {") + len("typedef struct cec_api {"):old.index("} cec_api_t;")]
face = old[old.index("typedef struct cec_face_api {") + len("typedef struct cec_face_api {"):old.index("} cec_face_api_t;")]

def split_params(p):
    out, depth, cur = [], 0, ""
    for ch in p:
        if ch == "(": depth += 1
        if ch == ")": depth -= 1
        if ch == "," and depth == 0: out.append(cur.strip()); cur = ""
        else: cur += ch
    if cur.strip(): out.append(cur.strip())
    return out

def members(src):
    src = re.sub(r"/\*.*?\*/", "", src, flags=re.S)
    out = []
    for st in src.split(";"):
        st = " ".join(st.split())
        if not st: continue
        m = re.fullmatch(r"(.+?)\(\*(\w+)\)\((.*)\)", st)
        if m:
            ret, name, params = m.group(1).strip(), m.group(2), m.group(3).strip()
            ps = [] if params in ("void", "") else split_params(params)
            named = []
            for i, q in enumerate(ps):
                fm = re.search(r"\(\*(\w+)\)", q)
                if fm: named.append((q, fm.group(1)))
                else:
                    nm = re.search(r"(\w+)\s*(\[\w*\])?$", q)
                    toks = q.replace("*", " ").split()
                    if len(toks) >= 2 and nm and nm.group(1) not in ("int", "float", "char", "void") and not q.endswith("*") and not re.fullmatch(r"(const\s+)?(unsigned\s+)?\w+\s*\**", q.strip()) :
                        named.append((q, nm.group(1)))
                    else:
                        named.append((q + f" a{i}", f"a{i}"))
            out.append(("fn", ret, name, named))
        else:
            out.append(("data", st))
    return out

M = members(body)
F = members(face)

# ---- mapping: old member -> Dock call ("x->f" = same arguments) or a C body ----
SAME = {}
for n in "lcd_window lcd_push lcd_push_color fill hline vline rect text text_width text_c bitmap big_digits clear status_bar title line circle img565 asset_img bottom_bar".split(): SAME[n] = "gfx->" + n
for n in "millis delay_ms beep vsnprintf quit backlight_wake data_read data_write data_size vlog asset_size asset_read launch_arg tray_set cpu_clock".split(): SAME[n] = "dk->" + n
SAME.update({"battery_pct": "sys->battery_pct", "key_down": "keys->down", "spi_read": "sys->spi_read"})
for n in "rx_tune rx_off rx_rssi rx_allowed tx_allowed chip_of bk_write bk_read vfo_get vfo_set vfo_select ch_count ch_read ch_write ch_delete ev_poll slot_info tx_info scan_info zone_label ch_used".split(): SAME[n] = "radio->" + n
SAME.update({"cw_tx_begin": "tx->carrier_begin", "cw_level": "tx->carrier_level", "cw_tx_end": "tx->carrier_end",
             "tx_audio_begin": "tx->audio_begin", "tx_audio_end": "tx->audio_end", "tx_audio_on": "tx->audio_on",
             "dtmf_send": "tx->dtmf_send", "dtmf_busy": "tx->dtmf_busy", "dtmf_abort": "tx->dtmf_abort"})
for o, n in [("si_power_up", "power_up"), ("si_power_down", "power_down"), ("si_tune", "tune"), ("si_volume", "volume"), ("si_mute", "mute"), ("si_bfo", "bfo"),
             ("si_rsq", "rsq"), ("si_set_prop", "set_prop"), ("si_audio", "audio"), ("si_cmd", "cmd"), ("si_read", "read"), ("si_ssb_ready", "ssb_ready"),
             ("b000", "b000"), ("b000_save", "b000_save"), ("sw_station", "sw_station"), ("bcast_set", "info_set")]: SAME[o] = "bcast->" + n
SAME.update({"speaker": "audio->speaker", "audio_in_start": "audio->in_start", "audio_in_stop": "audio->in_stop", "audio_out_start": "audio->out_start",
             "audio_out_stop": "audio->out_stop", "audio_stats": "audio->stats", "vox_level": "audio->vox_level", "rx_direct": "audio->rx_direct"})
SAME.update({"gps": "gps->get", "my_call": "gps->my_call", "my_grid": "gps->my_grid", "gps_info": "gps->info", "gps_sats": "gps->sats", "gps_nmea": "gps->nmea",
             "utc": "gps->utc", "nav_here": "gps->here"})
for n in "sinf cosf sqrtf log10f atan2f expf powf floorf".split(): SAME[n] = "mathf->" + n
for o, n in [("uart_open", "open"), ("uart_close", "close"), ("uart_available", "available"), ("uart_read", "read"), ("uart_write", "write"), ("uart_tx_free", "tx_free"), ("uart_set_baud", "set_baud")]: SAME[o] = "uart->" + n
for o in "wf_bytes begin end slot_start push full last_row decode_start decode_step make_tones tx_start tx_busy tx_abort".split(): SAME["ftx_" + o] = "ftx->" + o
for o in "begin end slot_start push full decode_start decode_step".split(): SAME["wspr_" + o] = "wspr->" + o
SAME.update({"lz4_decode": "codec->lz4_decode", "lz4_encode": "codec->lz4_encode"})
for o in "init encode decode enc_block dec_block".split(): SAME["g726_" + o] = "codec->g726_" + o
SAME.update({"tmp_count": "disk->count", "tmp_info": "disk->info", "tmp_find": "disk->find", "tmp_free": "disk->free_bytes", "tmp_total": "disk->total",
             "tmp_read": "disk->read", "tmp_append": "disk->append", "tmp_close": "disk->close", "tmp_delete": "disk->remove", "tmp_find_name": "disk->find_name",
             "tmp_create_ex": "disk->create"})
SAME.update({"font_open_asset": "font->open_asset", "font_open_file": "font->open_file", "font_text": "font->text", "font_width": "font->width", "font_ink": "font->ink"})
SAME.update({"sweep_start": "sweep->start", "sweep_poll": "sweep->poll", "sweep_stop": "sweep->stop"})
for o, n in [("aprs_state", "state"), ("aprs_heard_count", "heard_count"), ("aprs_heard", "heard"), ("aprs_msg_count", "msg_count"), ("aprs_msg", "msg"),
             ("aprs_send", "send"), ("aprs_beacon_now", "beacon_now"), ("aprs_info", "info")]: SAME[o] = "aprs->" + n
SAME.update({"theme_get": "sys->theme_get", "theme_set": "sys->theme_set", "power_info": "sys->power_info", "sys_info": "sys->sys_info",
             "cfg_info": "sys->cfg_info", "cfg_label": "sys->cfg_label", "cfg_set": "sys->cfg_set", "cfg_meta": "sys->cfg_meta",
             "evlog_count": "sys->evlog_count", "evlog_get": "sys->evlog_get", "evlog_clear": "sys->evlog_clear"})
for o, n in [("sat_get", "get"), ("sat_put", "put"), ("sat_del", "del"), ("sat_look", "look"), ("sat_next_pass", "next_pass"), ("wp_get", "wp_get"),
             ("wp_put", "wp_put"), ("wp_del", "wp_del"), ("nav_calc", "nav_calc")]: SAME[o] = "sat->" + n

SPECIAL = {
    "tmp_create": "return disk->create(type, param, rate_hz, name, 0);",
    "app_launch": "return dk->launch(name, 0, arg);",
    "bt_write": "uart->write(CEC_UART_BT, buf, (int)n);",
    "bt_getc": "uint8_t c; return uart->read(CEC_UART_BT, &c, 1) == 1 ? c : -1;",
    "svc_ctl": "return dk->res_ctl(cmd, arg);",
    "svc_info": "if (!out) return false; memset(out, 0, sizeof *out); uint32_t id = dk->res_ctl(0, 0); if (id == 0xFFFFFFFFu) return false; out->active = true; out->id = id; return true;",
    "face_part": "return skin && skin->h.ver >= 2 && skin->part(CEC_SCR_RADIO, part, kind, level, full);",
    "rec_start": "return false;", "rec_stop": "", "rec_active": "return false;", "rec_ms": "return 0;",
    "play_start": "(void)id; return false;", "play_stop": "", "play_active": "return false;", "play_pos_ms": "return 0;",
}
FACE = {"classic": "skin->classic", "vfo": "skin->vfo", "radio": "skin->radio", "panel_bg": "skin->panel_bg", "mid_digits": "gfx->mid_digits",
        "icon": "skin->icon", "canvas_open": "gfx->canvas_open", "canvas_flush": "gfx->canvas_flush", "screen": "skin->screen", "bcast": "skin->bcast",
        "main_ex": "skin->main_ex", "vfo_ex": "skin->vfo_ex"}

def wrapper(prefix, ret, name, named, target, special=None):
    params = ", ".join(q for q, _ in named) or "void"
    args = ", ".join(n for _, n in named)
    if special is not None: body = special
    else: body = ("" if ret == "void" else "return ") + f"{target}({args});"
    if name == "vsnprintf": body = f"return dk->vsnprintf({args});"
    return f"static {ret} {prefix}{name}({params}) {{ {body} }}\n"

out = ['/* compat_api.c - GENERATED by gen_compat.py: the old cec_api_t (CEC App Store v17) as calls of the Dock modules. Do not edit. */\n',
       '#include "compat_internal.h"\n\n']
table = [".version = 17, .size = sizeof(cec_api_t),", ".xram = 0, .xram_size = 0,", ".face = &s_face,"]
missing = []
for m in F:
    if m[0] != "fn": continue
    _, ret, name, named = m
    out.append(wrapper("f_", ret, name, named, FACE[name]))
out.append("static const cec_face_api_t s_face = { " + ", ".join(f".{m[2]} = f_{m[2]}" for m in F if m[0] == "fn") + " };\n\n")
for m in M:
    if m[0] != "fn": continue
    _, ret, name, named = m
    if name in SPECIAL: out.append(wrapper("w_", ret, name, named, None, SPECIAL[name]))
    elif name in SAME: out.append(wrapper("w_", ret, name, named, SAME[name]))
    else: missing.append(name); continue
    table.append(f".{name} = w_{name},")
out.append("\nconst cec_api_t g_compat_api = {\n    " + "\n    ".join(table) + "\n};\n")
open(os.path.join(HERE, "compat_api.c"), "w", encoding="utf-8", newline="\n").write("".join(out))
print(f"{sum(1 for m in M if m[0] == 'fn')} members, missing: {missing}")

# ---- cec_app.h for old apps ----
api_struct = old[old.index("typedef struct cec_face_api {"):old.index("} cec_face_api_t;") + len("} cec_face_api_t;")] + "\n\n" + \
             old[old.index("/* ---- the host API (function table given to start()) ---- */"):old.index("} cec_api_t;") + len("} cec_api_t;")]
flags = old[old.index("/* header flags:"):old.index("#ifndef CEC_HOST       /* the host firmware has these under its own names */")]
svc = old[old.index("enum { SVC_CMD_ID = 0 };"):old.index("/* serial ports for uart_open */")]
svc = re.sub(r"typedef struct \{\s*bool active;.*?\} cec_svc_info_t;", "", svc, flags=re.S)
hdr = f'''/*
 * cec_app.h - CEC App Store compatibility for the Dock (GENERATED by sdk/compat/gen_compat.py, do not edit).
 *
 * An app written for CECRT950ProNew (cec_api_t, `api->text(...)`) builds for the Dock unchanged: it includes this file (through
 * cec_appkit.h), its Makefile includes sdk/compat/compat.mk instead of the old app.mk, and sdk/compat/compat.c gives it the old
 * `api` table, whose members call the Dock modules. New code can use the modules directly (gfx->, radio-> ...) in the same app.
 * Not available on the Dock: api->xram (use sys->xram), the voice recorder / player stubs of API 6 (always false).
 */
#ifndef CEC_APP_H
#define CEC_APP_H
#define CEC_COMPAT 1
#include "cec_sdk.h"

#define CEC_API_VERSION   17u
{flags}
/* old kinds (the Dock: app 0, skin 1, resident 2, input 3; the old audio / service kinds are both "resident") */
enum {{ CAPP_KIND_APP = 0, CAPP_KIND_SKIN = 1, CAPP_KIND_AUDIO = 2, CAPP_KIND_SERVICE = 2 }};
{svc}
typedef struct {{ bool active; uint32_t id; uint16_t tray_color; uint16_t tray_blink_ms; char name[17]; }} cec_svc_info_t;

{api_struct}

#endif
'''
open(os.path.join(HERE, "cec_app.h"), "w", encoding="utf-8", newline="\n").write(hdr)
