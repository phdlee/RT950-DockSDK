"""
mkcpk.py - build a Dock package (.cpk) from package.json and the linked component images.

    python -I mkcpk.py package.json out.cpk            build (component "bin" paths are relative to package.json)
    python -I mkcpk.py --info file.cpk                 print what is inside a package

package.json (every key except name / components / entries is optional):
{
  "name": "Hello", "version": "1.0", "author": "KD8CEC", "desc": "what it does (63 characters)",
  "kind": "app",                      app | skin | resident | input | popup   (the main kind: what the package manager shows)
  "categories": ["radio", "tools"],   REQUIRED, 1..3 of: radio digital aprs satellite gps tools utility game emulator skin input
                                      audio logging emergency learning system
  "description": "...",               REQUIRED, 40..1000 bytes: what it does, for whom, how to use it (app store, AI assistant)
  "date": "2026-11-25",               optional (default: the build date), shown in the Dock's About
  "dock_api": 8,                      optional: the lowest Dock version (dk->version) the package runs on. Default: the version of this
                                      SDK (cec_dock.h CEC_DOCK_VERSION). Lower it only when the code checks dk->version before newer calls
  "role": 0,                          0 none, 1 main, 2 radio, 3 recorder (one package per role)
  "perms": ["tx", "gps"],             tx radio chwrite gps uart xram bcast audio pkg
  "data_kb": 4,                       own data area behind the package (dk->data_read / data_write), 0..64
  "autostart": false,                 skin / resident / input: activate it when it is installed
  "icon": "icon.png", "icon_fg": "#FFFFFF", "icon_bg": "#1E6FD0",     package icon: PNG or 32 x 32 icon.txt art; a white glyph PNG is drawn in icon_fg,
                                                                       a colour PNG becomes a full colour 58 x 58 icon ("icon_style": "auto" / "glyph" / "color")
  "assets": "build/assets.bin",       read-only blob (mkassets.py), dk->asset_read / gfx->asset_img / font->open_asset
  "components": [ {"kind": "app", "bin": "build/main.bin"}, {"kind": "skin", "bin": "build/skin.bin"} ],
  "entries": [
     {"name": "Hello", "comp": 0, "id": 0, "menu": true, "icon": "hello.png", "icon_fg": "#FFFFFF", "icon_bg": "#008040"},
     {"name": "Tools", "comp": 0, "id": 1, "menu": "advanced"},
     {"name": "My menu", "comp": 0, "id": 2, "screen": "launcher"}       a skin package: replaces Dock screen "launcher" (or a number 0..50,
  ],                                                                       51.. = a screen of its own; see docs/SCREENS.md)
  "settings": [
     {"key": "beep", "label": "Key beep", "type": "bool", "default": 1, "system": true},
     {"key": "level", "label": "Level", "type": "int", "min": 0, "max": 9, "default": 5, "unit": "dB", "step": 1, "system": true},
     {"key": "mode", "label": "Mode", "type": "enum", "options": ["Fast", "Slow"], "default": 0, "system": true},
     {"key": "call", "label": "Call sign", "type": "text", "size": 10, "default": "N0CALL", "system": true},
     {"key": "freq", "label": "Frequency", "type": "freq", "min": 2700000, "max": 2800000, "default": 2726500, "step": 500},
     {"key": "ft8", "label": "FT8 Setup", "type": "group", "items": [          a group: System Settings shows "FT8 Setup  >", its
        {"key": "auto", "label": "Auto select", "type": "bool", "default": 1},     items one level down (no group in a group)
        {"key": "area", "label": "Area", "type": "enum", "options": ["EU", "NA", "AS"]} ]}
  ]
}
The setting values live in a settings sector behind the package; the app reads them with dk->cfg_get / dk->cfg_text and
"system": true also shows them in System Settings > Apps. Deleting the package deletes its settings and data.
"""
import json, os, re, struct, sys, zlib
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import lz4pack, iconlib

CPK_MAGIC, CPK_HDR_VER, CPK_HDR = 0x314B5043, 1, 256
CCMP_MAGIC, CCMP_HDR = 0x504D4343, 64
KINDS = {"app": 0, "skin": 1, "resident": 2, "input": 3, "popup": 4}
CATS = ["radio", "digital", "aprs", "satellite", "gps", "tools", "utility", "game", "emulator", "skin", "input", "audio",
        "logging", "emergency", "learning", "system"]                 # cec_dock.h CPK_CAT_* bit order
SIZES = {"custom": 0, "standard": 0x10, "full": 0x20}
KEYS = {"SIDE_A": 0, "SIDE_B": 1, "VM": 2, "AB": 3, "LEFT": 4, "RIGHT": 5, "MENU": 6, "UP": 7, "DOWN": 8, "EXIT": 9, "1": 10, "2": 11, "3": 12,
        "*": 13, "STAR": 13, "4": 14, "5": 15, "6": 16, "0": 17, "7": 18, "8": 19, "9": 20, "#": 21, "HASH": 21}
SLOT = {0: 0x080D0000, 1: 0x080F0800, 2: 0x080EB000, 3: 0x080FC800, 4: 0x080FC800}      # 4 popup: the input slot
SLOT_SIZE = {0: 0x1B000, 1: 0xC000, 2: 0x5000, 3: 0x3000, 4: 0x3000}
PERMS = {"tx": 1, "radio": 2, "chwrite": 4, "gps": 8, "uart": 16, "xram": 32, "bcast": 64, "audio": 128, "pkg": 256}
STYPES = {"bool": 0, "int": 1, "enum": 2, "text": 3, "freq": 4, "group": 5}
SCREENS = {"main": 0, "menu": 1, "settings": 1, "radio": 2, "spectrum": 3, "launcher": 4, "apps": 5, "appset": 6, "search": 7,
           "noaa": 8, "aprs": 9, "scanqt": 10, "info": 11, "repeater": 12, "about": 13}


def sdk_dock_version():
    h = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "include", "cec_dock.h")
    return int(re.search(r"#define\s+CEC_DOCK_VERSION\s+(\d+)", open(h, encoding="utf-8").read()).group(1))


def crc32(b): return zlib.crc32(b) & 0xFFFFFFFF
def al4(b): return b + b"\0" * (-len(b) % 4)
def text(s, n): b = str(s).encode("utf-8")[:n - 1]; return b + b"\0" * (n - len(b))


def component(path, kind, pack=True, dock_api=None):
    raw = bytearray(al4(open(path, "rb").read()))
    magic, hv, dapi = struct.unpack_from("<IHH", raw, 0)
    if magic != CCMP_MAGIC: sys.exit(f"{path}: not a Dock component (link it with sdk/lib/crt0.c and sdk/link/<kind>.ld)")
    exec_base, start = struct.unpack_from("<II", raw, 16)
    ckind = struct.unpack_from("<H", raw, 32)[0]
    if ckind != kind: sys.exit(f"{path}: component kind {ckind} but package.json says {kind}")
    if exec_base != SLOT[kind]: sys.exit(f"{path}: linked for {exec_base:#x}, the slot of this kind is {SLOT[kind]:#x}")
    if len(raw) > SLOT_SIZE[kind]: sys.exit(f"{path}: {len(raw)} bytes, the slot holds {SLOT_SIZE[kind]}")
    if dock_api: struct.pack_into("<H", raw, 6, dock_api)          # the lowest Dock version (crt0.c: the SDK's)
    struct.pack_into("<I", raw, 8, len(raw))                       # image_size
    struct.pack_into("<I", raw, 12, 0)                             # crc32 = 0 while computing
    struct.pack_into("<H", raw, 34, 0)                             # flags
    struct.pack_into("<II", raw, 36, 0, 0)                         # raw_size, raw_crc32
    rc = crc32(bytes(raw))
    struct.pack_into("<I", raw, 12, rc)
    if pack:
        body = lz4pack.compress(bytes(raw[CCMP_HDR:]))
        if len(body) + CCMP_HDR < len(raw) * 0.97:
            h = bytearray(raw[:CCMP_HDR])
            stored_len = CCMP_HDR + len(body)
            struct.pack_into("<I", h, 8, stored_len)
            struct.pack_into("<I", h, 12, 0)
            struct.pack_into("<H", h, 34, 1)                       # CCMP_F_LZ4
            struct.pack_into("<II", h, 36, len(raw), rc)
            img = bytearray(h) + body
            struct.pack_into("<I", img, 12, crc32(bytes(img)))
            return bytes(img), len(raw)
    return bytes(raw), len(raw)


def build(json_path, out_path):
    base = os.path.dirname(os.path.abspath(json_path))
    m = json.load(open(json_path, encoding="utf-8"))
    P = lambda p: os.path.join(base, p)
    kind = KINDS[m.get("kind", "app")]
    comps = m.get("components") or []
    if not 1 <= len(comps) <= 7: sys.exit("1 .. 7 components")
    entries = m.get("entries") or []
    if not entries:                                                 # a single app: one entry named like the package
        entries = [{"name": m["name"], "comp": 0, "id": 0, "menu": kind == 0}]
    if len(entries) > 16: sys.exit("at most 16 entries")
    sets = []                                                       # groups flattened: header (type 5, size = members) then its items
    for s in m.get("settings") or []:
        if s.get("type") == "group":
            items = s.get("items") or []
            if any(x.get("type") == "group" for x in items): sys.exit(f"group {s.get('key')}: one level only (no group in a group)")
            sets.append(dict(s, size=len(items))); sets.extend(dict(x, system=x.get("system", s.get("system", True))) for x in items)
        else: sets.append(s)
    if len(sets) > 32: sys.exit("at most 32 settings (group headers count)")
    perms = 0
    for p in m.get("perms", []):
        if p not in PERMS: sys.exit(f"perms: no permission {p!r} (use {', '.join(PERMS)})")
        perms |= PERMS[p]
    newest = sdk_dock_version(); dock_api = int(m.get("dock_api", newest))
    if not 1 <= dock_api <= newest: sys.exit(f"dock_api: 1 .. {newest} (this SDK is for Dock version {newest})")

    strings = bytearray(b"\0")                                      # offset 0 = ""
    def sadd(s):
        b = s.encode("utf-8") + b"\0"
        i = strings.find(b)
        if i >= 0 and (i == 0 or strings[i - 1] == 0): return i
        o = len(strings); strings.extend(b); return o

    # settings: value offsets in the block
    stab, voff = bytearray(), 0
    for s in sets:
        t = STYPES[s.get("type", "int")]
        if t == 5:                                                  # group header: no value
            flags = 1 if s.get("system", True) else 0
            stab += struct.pack("<12s20sBBHiiiHBB", text(s["key"], 12), text(s.get("label", s["key"]), 20), 5, flags, 0, 0, 0, 0, sadd(s.get("help", "")), int(s["size"]), 1)
            continue
        size = int(s.get("size", 16)) if t == 3 else 4
        if t == 3 and not 2 <= size <= 64: sys.exit(f"setting {s['key']}: text size 2..64")
        mn, mx = int(s.get("min", 0)), int(s.get("max", 1 if t == 0 else 100))
        if t == 2:
            opts = s.get("options") or []
            mn, mx = 0, max(0, len(opts) - 1)
            optoff = sadd("|".join(opts))
        elif t == 3: optoff = sadd(str(s.get("default", "")))
        else: optoff = sadd(str(s.get("unit", "")))
        d = 0 if t == 3 else int(s.get("default", mn))
        if t == 0: mn, mx = 0, 1
        flags = (1 if s.get("system", True) else 0) | (2 if s.get("app_editor") else 0) | (4 if s.get("readonly") else 0)
        stab += struct.pack("<12s20sBBHiiiHBB", text(s["key"], 12), text(s.get("label", s["key"]), 20), t, flags, voff, d, mn, mx, optoff, size, int(s.get("step", 1)) & 255)
        voff += (size + 3) // 4 * 4
    # categories (1..3, required) and the long description (required: the app store and AI assistants read it) + date
    cats = m.get("categories")
    if not cats or not isinstance(cats, list) or not 1 <= len(cats) <= 3 or any(c not in CATS for c in cats):
        sys.exit(f'package.json "categories": 1 to 3 of {", ".join(CATS)}')
    catbits = sum(1 << CATS.index(c) for c in set(cats))
    about = str(m.get("description", "")).strip()
    if len(about) < 40: sys.exit('package.json "description": required, at least 40 characters - what the app does, for whom, how to use it (read by people and AI assistants)')
    if len(about.encode("utf-8")) > 1000: sys.exit('package.json "description": at most 1000 bytes')
    if not str(m.get("desc", "")).strip(): sys.exit('package.json "desc": required (one line, 63 characters)')
    import datetime
    date = str(m.get("date") or datetime.date.today().isoformat())[:10]
    about_off = len(strings); strings.extend(date.encode() + b"\0" + about.encode("utf-8") + b"\0")
    if about_off > 0xFFFF: sys.exit("string pool too large")
    cfg_bytes = 8 + voff if sets else 0
    if cfg_bytes > 4096: sys.exit("settings need more than 4 KB")

    # icons
    def icon(o, dflt_bg):
        p = o.get("icon")
        return iconlib.load_icon(P(p), o.get("icon_style", m.get("icon_style", "auto")), o.get("icon_bg", dflt_bg)) if p else None
    pkg_icon = icon(m, "#294A7B")
    eicons = [icon(e, m.get("icon_bg", "#294A7B")) for e in entries]
    RGB = 58 * 58 * 2

    # layout: header | entries | settings | strings | components | icons | assets
    n_e = len(entries)
    off = CPK_HDR
    entry_off = off; off += 28 * n_e
    set_off = off if sets else 0; off += len(stab)
    str_off = off; off += len(al4(bytes(strings)))
    cimgs = []
    for c in comps:
        k = KINDS[c["kind"]]
        img, raw = component(P(c["bin"]), k, c.get("lz4", True), dock_api)
        if kind == 1 and k == 0 and raw > 0xC000: sys.exit(f"{c['bin']}: an app component of a skin package may be at most 48 KB ({raw} B)")
        cimgs.append((off, img, k, raw)); off += len(al4(img))
    icon_at = {}
    if pkg_icon: icon_at["pkg"] = off; off += len(pkg_icon)
    for i, ic in enumerate(eicons):
        if ic: icon_at[i] = off; off += len(ic)
    asset = open(P(m["assets"]), "rb").read() if m.get("assets") else b""
    asset_off = off if asset else 0; off += len(al4(asset))
    total = off

    etab = bytearray()
    for i, e in enumerate(entries):
        scr = e.get("screen", 255)
        if isinstance(scr, str): scr = SCREENS[scr]
        menu = e.get("menu", scr == 255)
        flags = (1 if menu else 0) | (2 if menu == "advanced" else 0) | (4 if eicons[i] and len(eicons[i]) == RGB else 0)
        if e.get("size") is not None:
            if e["size"] not in SIZES: sys.exit(f"entry {e['name']}: size custom | standard | full")
            flags |= SIZES[e["size"]]
        if e.get("hotkey") is not None:                     # popup entries: hold this key on the main screen to open it
            hk = str(e["hotkey"]).upper()
            if hk not in KEYS: sys.exit(f"entry {e['name']}: hotkey {e['hotkey']!r} (use 0-9 * # or a key name)")
            if comps[int(e.get("comp", 0))]["kind"] != "popup": sys.exit(f"entry {e['name']}: a hotkey needs a popup component")
            scr, flags = KEYS[hk], flags | 8
        # work10: "radio_app": true (the package, or one entry) = the entry may be started from the broadcast receiver (MENU held there):
        # it only uses the receiver's audio (decoders); it never tunes, changes the mode or transmits while started that way
        if e.get("radio_app", m.get("radio_app", False)): flags |= 0x40
        # work11: "float_watch": true = the radio keeps receiving behind the app: a reception shows the main screen, 5 s after it
        # the Dock starts the app again (Dock 9, CPK_EF_FLOAT_WATCH)
        if e.get("float_watch", m.get("float_watch", False)): flags |= 0x80
        fg = iconlib.rgb565(e["icon_fg"]) if "icon_fg" in e else 0
        bg = iconlib.rgb565(e["icon_bg"]) if "icon_bg" in e else 0
        etab += struct.pack("<16sBBBBHHI", text(e["name"], 16), int(e.get("comp", 0)), int(e.get("id", i)), scr & 255, flags, fg, bg, icon_at.get(i, 0))
        if int(e.get("comp", 0)) >= len(comps): sys.exit(f"entry {e['name']}: no component {e.get('comp')}")

    h = bytearray(CPK_HDR)
    struct.pack_into("<IHHII", h, 0, CPK_MAGIC, CPK_HDR_VER, dock_api, total, 0)
    h[16:32] = text(m["name"], 16); h[32:40] = text(m.get("version", "1.0"), 8); h[40:56] = text(m.get("author", ""), 16); h[56:120] = text(m.get("desc", ""), 64)
    struct.pack_into("<HHHHI", h, 120, kind, int(m.get("role", 0)), cfg_bytes, int(m.get("data_kb", 0)), perms)
    struct.pack_into("<BBBB", h, 132, len(comps), n_e, len(sets), (1 if m.get("autostart") else 0) | (2 if pkg_icon and len(pkg_icon) == RGB else 0))
    struct.pack_into("<HHI", h, 136, iconlib.rgb565(m.get("icon_fg", "#FFFFFF")), iconlib.rgb565(m.get("icon_bg", "#294A7B")), icon_at.get("pkg", 0))
    struct.pack_into("<IIIIII", h, 144, asset_off, len(asset), entry_off, set_off, str_off, len(strings))
    for i, (o, img, k, raw) in enumerate(cimgs): struct.pack_into("<IIB3x", h, 168 + 12 * i, o, len(img), k)
    struct.pack_into("<HH", h, 252, catbits, about_off)

    out = bytearray(h) + etab + stab + al4(bytes(strings))
    for o, img, k, raw in cimgs:
        assert len(out) == o; out += al4(img)
    if pkg_icon: out += pkg_icon
    for ic in eicons:
        if ic: out += ic
    out += al4(asset)
    assert len(out) == total, (len(out), total)
    struct.pack_into("<I", out, 12, crc32(bytes(out)))
    os.makedirs(os.path.dirname(os.path.abspath(out_path)) or ".", exist_ok=True)
    open(out_path, "wb").write(out)
    span = (total + 4095) // 4096 * 4096 + (4096 if cfg_bytes else 0) + int(m.get("data_kb", 0)) * 1024
    print(f"{out_path}: {m['name']} {len(comps)} component(s) {', '.join(f'{k}:{len(img)}/{raw} B' for _, img, k, raw in cimgs)}, "
          f"{n_e} entr{'y' if n_e == 1 else 'ies'}, {len(sets)} setting(s), {total} B, pool span {span // 1024} KB")


def info(path):
    d = open(path, "rb").read()
    magic, hv, dapi, size, crc = struct.unpack_from("<IHHII", d, 0)
    s = lambda o, n: d[o:o + n].split(b"\0")[0].decode(errors="replace")
    ok = crc32(d[:12] + b"\0\0\0\0" + d[16:size]) == crc
    kind, role, cfgb, dkb, perms = struct.unpack_from("<HHHHI", d, 120)
    nc, ne, ns, fl = struct.unpack_from("<BBBB", d, 132)
    print(f"{s(16, 16)} v{s(32, 8)} by {s(40, 16)}  kind {kind} role {role}  {size} B  CRC {'ok' if ok else 'BAD'}  dock api {dapi}")
    print(f"  needs Dock version {dapi}  perms {perms:#x}  settings {ns} ({cfgb} B)  data {dkb} KB  flags {fl:#x}  desc: {s(56, 64)}")
    cb, ao = struct.unpack_from("<HH", d, 252)
    sto0 = struct.unpack_from("<I", d, 160)[0]
    print(f"  categories: {', '.join(c for i, c in enumerate(CATS) if cb >> i & 1) or '-'}" + (f"  date {s(sto0 + ao, 11)}" if ao else ""))
    if ao: print(f"  description: {d[sto0 + ao + 11:].split(bytes(1))[0].decode(errors='replace')}")
    eo, so, sto = struct.unpack_from("<III", d, 152)
    for i in range(nc):
        o, n, k = struct.unpack_from("<IIB", d, 168 + 12 * i)
        fl2, raw = struct.unpack_from("<HI", d, o + 34)
        print(f"  component {i}: kind {k} @{o} {n} B{' LZ4 -> ' + str(raw) if fl2 & 1 else ''}")
    for i in range(ne):
        nm, comp, eid, scr, f, fg, bg, io = struct.unpack_from("<16sBBBBHHI", d, eo + 28 * i)
        print(f"  entry {i}: {nm.split(b'\0')[0].decode()!r} comp {comp} id {eid} screen {scr} flags {f} icon {io}")
    for i in range(ns):
        k, lab, t, f, off, dv, mn, mx, opt, sz, st = struct.unpack_from("<12s20sBBHiiiHBB", d, so + 52 * i)
        print(f"  setting {i}: {k.split(b'\0')[0].decode()} '{lab.split(b'\0')[0].decode()}' type {t} off {off} def {dv} [{mn}..{mx}] {s(sto + opt, 48)!r}")


if __name__ == "__main__":
    if len(sys.argv) == 3 and sys.argv[1] == "--info": info(sys.argv[2])
    elif len(sys.argv) == 3: build(sys.argv[1], sys.argv[2])
    else: print(__doc__)
