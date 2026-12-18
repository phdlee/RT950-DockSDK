"""mkmanual.py - an app's manual for people and AI assistants (work14): `manual.json` in the package folder -> `build/<pkg>.json`
next to the .cpk (the same name as the package file). Not compiled into the package: the CEC RT-950 Manager shows it as the app's
manual and its AI assistant answers "how do I ..." questions from it. docs/APP_MANUAL.md describes the fields.

    python -I mkmanual.py manual.json build/cecsat.json [package.json]     check, fill name / version / pkg from package.json, write
    python -I mkmanual.py --template "CEC SAT"                             print a manual.json to start from"""
import json, sys

REQ = ["summary", "keys", "how_to"]
TEMPLATE = {
    "summary": "One or two sentences: what the app is for and who uses it.",
    "requires": ["permissions or data the user must have (e.g. 'sats.tle and satinfo.db from the Manager', 'GPS time')"],
    "screens": [{"name": "MAIN", "what": "what the screen shows, top to bottom"}],
    "keys": [{"key": "MENU", "action": "what it does"}, {"key": "EXIT", "action": "leave"}],
    "how_to": [{"task": "a thing the user wants to do", "steps": ["press ...", "then ..."]}],
    "faq": [{"q": "a question users ask", "a": "the short answer"}],
    "limits": ["what it does not do (so an assistant does not promise it)"],
}


def main(a):
    if a and a[0] == "--template":
        t = dict(TEMPLATE); t = {"name": a[1] if len(a) > 1 else "My App", **t}
        print(json.dumps(t, indent=2, ensure_ascii=False)); return
    src, dst = a[0], a[1]
    m = json.load(open(src, encoding="utf-8"))
    miss = [k for k in REQ if not m.get(k)]
    if miss: sys.exit("%s: missing %s (docs/APP_MANUAL.md)" % (src, ", ".join(miss)))
    for k in m.get("keys", []):
        if not k.get("key") or not k.get("action"): sys.exit("%s: every key needs 'key' and 'action'" % src)
    for h in m.get("how_to", []):
        if not h.get("task") or not h.get("steps"): sys.exit("%s: every how_to needs 'task' and 'steps'" % src)
    if len(a) > 2:
        p = json.load(open(a[2], encoding="utf-8"))
        out = {"format": "cec-app-manual/1", "name": p.get("name"), "version": p.get("version"), "author": p.get("author"),
               "categories": p.get("categories"), "description": p.get("description")}
        out.update({k: v for k, v in m.items() if k not in out or out[k] is None})
    else:
        out = {"format": "cec-app-manual/1", **m}
    json.dump(out, open(dst, "w", encoding="utf-8"), indent=1, ensure_ascii=False)
    print("%s: manual, %d keys, %d how-tos, %d faq" % (dst, len(out.get("keys", [])), len(out.get("how_to", [])), len(out.get("faq", []))))


if __name__ == "__main__":
    main(sys.argv[1:])
