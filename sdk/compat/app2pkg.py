"""app2pkg.py - app.json (CEC App Store) -> package.json (Dock) for one compat component built as build/c.bin.
    python -I app2pkg.py app.json build/package.json app|skin|resident"""
import json, os, sys
src, dst, kind = sys.argv[1], sys.argv[2], sys.argv[3]
a = json.load(open(src, encoding="utf-8"))
base, out = os.path.dirname(os.path.abspath(src)), os.path.dirname(os.path.abspath(dst))
rel = lambda p: os.path.relpath(os.path.join(base, p), out).replace("\\", "/")
FL = {"TX": "tx", "SI4732": "bcast", "AUDIO_IN": "audio", "GPS": "gps", "BT": "uart", "UART": "uart", "XRAM": "xram", "RADIOCTL": "radio", "CHWRITE": "chwrite"}
ROLE = {"main": 1, "radio": 2, "recorder": 3}
role = a.get("role", 0); role = ROLE.get(role, role) if isinstance(role, str) else role
desc = (a.get("desc") or a.get("description") or a["name"])[:63]
about = (a.get("description") or a.get("desc") or "").strip()
if len(about) < 40:
    about = (about + f" Dock package '{a['name']}' ({kind}). See the app for keys and settings.").strip()
    if len(about) < 40:
        about = f"{a['name']}: a Dock {kind} package. Open it from the menu; see on-screen help for keys and settings."
cats = a.get("categories")
if not cats:
    cats = {"app": ["utility"], "skin": ["skin"], "resident": ["system"], "input": ["input"], "popup": ["utility"]}.get(kind, ["utility"])
p = {"name": a["name"], "version": a.get("version", "1.0"), "author": a.get("author", ""), "desc": desc,
     "categories": cats, "description": about,
     "kind": kind, "role": role, "perms": sorted({FL[f] for f in a.get("flags", []) if f in FL}), "data_kb": a.get("data_kb", 0),
     "icon_fg": a.get("icon_fg", "#FFFFFF"), "icon_bg": a.get("icon_bg", "#294A7B"),
     "components": [{"kind": kind, "bin": "c.bin"}],
     "entries": [{"name": a["name"][:15], "comp": 0, "id": 0, "menu": (kind == "app" and a.get("shortcut", True)) or ("advanced" if kind != "app" else False)}]}
if role == 2 and kind == "app": p["entries"][0]["menu"] = True
if a.get("icon"): p["icon"] = rel(a["icon"])
if a.get("assets"): p["assets"] = rel(a["assets"])
if a.get("autostart") or (kind != "app" and role): p["autostart"] = True
if a.get("settings"): p["settings"] = a["settings"]
json.dump(p, open(dst, "w", encoding="utf-8"), indent=1)
print(f"{dst}: {p['name']} ({kind}, role {role})")
