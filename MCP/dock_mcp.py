#!/usr/bin/env python3
"""
dock_mcp.py - MCP server (stdio) of the CEC Dock app kit: everything an AI agent needs to write, build and test RT-950 Dock
packages - the SDK documents, the API, the samples, a package template, the build, package info, the automated tests and a
live emulator session (install, run, keys, screenshots, log). Python 3.8+, no packages needed (Pillow only for the build of
icons / fonts, as the SDK itself).

Register it in your agent (see MCP/README.md), or run once:

    python -I MCP/install.py --project <your-app-folder>

Relative paths in tool arguments are relative to DOCK_WORKSPACE (environment) or the server's working directory; kit paths
such as "samples/hello" work too. The kit root is the parent of this MCP/ folder, or DOCK_KIT if set.
"""
import base64, glob, io, json, os, re, subprocess, sys, tempfile, threading, traceback

HERE = os.path.dirname(os.path.abspath(__file__))
KIT = os.environ.get("DOCK_KIT") or ""
KIT = os.path.abspath(KIT if KIT and "${" not in KIT else os.path.dirname(HERE))
SDK = os.path.join(KIT, "sdk")
TOOLS = os.path.join(SDK, "tools")
DOCS = os.path.join(KIT, "docs")
sys.path.insert(0, TOOLS)
PROTOCOL = "2024-11-05"
VERSION = "1.3"


def _kit_ok():
    return os.path.exists(os.path.join(SDK, "include", "cec_dock.h")) and os.path.exists(os.path.join(TOOLS, "docktest.py"))


# the folder relative paths start at; an editor that does not expand "${workspaceFolder}" hands it over as it is: ignore that
WORKSPACE = os.environ.get("DOCK_WORKSPACE") or ""
if not WORKSPACE or "${" in WORKSPACE: WORKSPACE = os.getcwd()


# ---------------------------------------------------------------- helpers
def resolve(p, must_exist=False):
    """absolute, else DOCK_WORKSPACE / cwd, else the kit root (samples/hello)"""
    if not p: raise ValueError("path missing")
    if os.path.isabs(p): out = p
    else:
        cands = [os.path.join(WORKSPACE, p), os.path.join(KIT, p)]
        out = next((c for c in cands if os.path.exists(c)), cands[0])
    out = os.path.normpath(out)
    if must_exist and not os.path.exists(out): raise FileNotFoundError(out)
    return out


def run(cmd, cwd=None, timeout=600):
    p = subprocess.run(cmd, cwd=cwd, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, encoding="utf-8", errors="replace",
                       timeout=timeout, shell=False)
    return p.returncode, p.stdout


def tail(s, n=80):
    l = s.rstrip().splitlines()
    return "\n".join(l[-n:]) if len(l) > n else s.rstrip()


def py(script, *args, cwd=None, timeout=600):
    return run([sys.executable, "-I", os.path.join(TOOLS, script)] + [str(a) for a in args], cwd=cwd, timeout=timeout)


# ---------------------------------------------------------------- docs / api / samples
def t_kit_info():
    fw = sorted(glob.glob(os.path.join(KIT, "firmware", "*.BTF")), key=os.path.getmtime, reverse=True)
    emu = os.path.join(KIT, "emulator", "Rt950Cli.exe")
    import checkenv
    env, _ = checkenv.report()
    lines = [
        "CEC Dock MCP %s" % VERSION,
        "kit:       %s%s" % (KIT.replace("\\", "/"), "" if _kit_ok() else "  (INCOMPLETE)"),
        "workspace: %s" % WORKSPACE.replace("\\", "/"),
        "sdk:       %s" % SDK.replace("\\", "/"),
        "docs:      %s" % DOCS.replace("\\", "/"),
        "emulator:  %s%s" % (emu.replace("\\", "/"), "  ok" if os.path.exists(emu) else "  MISSING"),
        "firmware:  %s" % ((fw[0].replace("\\", "/") + "  ok") if fw else "MISSING (put CECRT950ProBase.BTF in firmware/)"),
        "",
        "Tools on this PC:",
        env,
        "",
        "Install into a project:  python -I MCP/install.py --project <folder>",
        "Self-test:               python -I MCP/selftest.py",
        "First step for agents:   docs_read SDK_GUIDE",
    ]
    return "\n".join(lines)


def t_docs_list():
    out = []
    for f in sorted(glob.glob(os.path.join(DOCS, "*.md"))):
        first = open(f, encoding="utf-8").readline().strip("# \n")
        out.append(f"{os.path.basename(f):22s} {first}")
    mcp_docs = sorted(glob.glob(os.path.join(HERE, "*.md")))
    mcp_docs = [f for f in mcp_docs if os.path.basename(f).upper() not in ("AGENTS.MD", "README.MD")]
    extra = ""
    if mcp_docs:
        extra = "\n\nMCP extras (Rust etc.):\n" + "\n".join(
            f"{os.path.basename(f):22s} {open(f, encoding='utf-8').readline().strip('# \n')}" for f in mcp_docs)
    return "Kit documents (read SDK_GUIDE.md first, then API_REFERENCE.md):\n" + "\n".join(out) + extra + \
        "\n\nAlso: README.md (kit root), sdk/include/cec_dock.h + sdk/include/cec/*.h (the API, source of truth)."


def t_docs_read(name, section=None):
    n = name if name.endswith(".md") or "/" in name or "\\" in name else name + ".md"
    cands = [os.path.join(DOCS, n), os.path.join(HERE, n), os.path.join(KIT, n), os.path.join(SDK, n)]
    f = next((c for c in cands if os.path.exists(c)), None)
    if not f: raise FileNotFoundError(f"no document {name}; docs_list shows them")
    t = open(f, encoding="utf-8").read()
    if section:
        m = re.search(r"^(#+)\s+[^\n]*" + re.escape(section) + r"[^\n]*\n", t, re.M | re.I)
        if not m: return f"(no section matching {section!r}; headings: " + ", ".join(re.findall(r"^#+\s+(.*)$", t, re.M)) + ")"
        lvl = len(m.group(1)); rest = t[m.end():]
        e = re.search(r"^#{1,%d}\s" % lvl, rest, re.M)
        return m.group(0) + (rest[:e.start()] if e else rest)
    return t


def t_api_search(query, max_results=40):
    """search the API (headers) for a function / type / constant"""
    rx = re.compile(query, re.I) if any(c in query for c in ".*[]()|^$\\") else re.compile(re.escape(query), re.I)
    hits = []
    for f in [os.path.join(SDK, "include", "cec_dock.h"), os.path.join(SDK, "include", "cec_sdk.h")] + sorted(glob.glob(os.path.join(SDK, "include", "cec", "*.h"))):
        mod = os.path.relpath(f, SDK).replace("\\", "/")
        for i, l in enumerate(open(f, encoding="utf-8").read().splitlines(), 1):
            if rx.search(l): hits.append(f"{mod}:{i}: {l.strip()[:220]}")
            if len(hits) >= max_results: break
    return "\n".join(hits) or "no match (try a shorter word; api_header gives a whole module)"


def t_api_header(module):
    m = module.lower().replace(".h", "")
    f = os.path.join(SDK, "include", "cec_dock.h") if m in ("dock", "cec_dock") else \
        os.path.join(SDK, "include", "cec_sdk.h") if m in ("sdk", "cec_sdk") else os.path.join(SDK, "include", "cec", m + ".h")
    if not os.path.exists(f):
        return "modules: dock, sdk, " + ", ".join(os.path.basename(x)[:-2] for x in sorted(glob.glob(os.path.join(SDK, "include", "cec", "*.h"))))
    return open(f, encoding="utf-8").read()


def t_samples_list():
    out = []
    for d in sorted(glob.glob(os.path.join(KIT, "samples", "*")) + glob.glob(os.path.join(KIT, "apps", "*"))):
        pj = os.path.join(d, "package.json")
        if not os.path.exists(pj): continue
        try: j = json.load(open(pj, encoding="utf-8"))
        except Exception: continue
        comps = ",".join(c.get("kind", "?") for c in j.get("components", []))
        out.append(f"{os.path.relpath(d, KIT).replace(os.sep, '/'):22s} {j.get('kind', 'app'):8s} [{comps}]  {j.get('desc', '')}")
    return "\n".join(out)


def t_sample_read(path, file=None):
    d = resolve(path, True)
    if os.path.isfile(d): return open(d, encoding="utf-8", errors="replace").read()
    if file: return open(os.path.join(d, file), encoding="utf-8", errors="replace").read()
    files = [os.path.relpath(f, d).replace(os.sep, "/") for f in glob.glob(os.path.join(d, "**", "*"), recursive=True)
             if os.path.isfile(f) and "build" not in os.path.relpath(f, d).split(os.sep) and f.endswith((".c", ".h", ".json", "Makefile", ".txt", ".md"))]
    out = [f"files: {', '.join(sorted(files))}"]
    for f in ("package.json", "Makefile", "main.c", "test.json"):
        p = os.path.join(d, f)
        if os.path.exists(p): out.append(f"\n===== {f}\n" + open(p, encoding="utf-8", errors="replace").read())
    return "\n".join(out)


# ---------------------------------------------------------------- build / package / test
def t_new_package(folder, name, kind="app"):
    d = resolve(folder)
    rc, out = py("newpkg.py", d, name, "--kind", kind)
    if rc: raise RuntimeError(out)
    return out + f"\nNext: edit {d}/main.c, then build(folder) and test(folder)."


def make_cmd():
    if os.name == "nt": return ["cmd", "/c", "make"]
    return ["make"]


def t_build(folder, clean=False):
    d = resolve(folder, True)
    if clean: run(make_cmd() + ["clean"], cwd=d)
    rc, out = run(make_cmd(), cwd=d)
    cpk = sorted(glob.glob(os.path.join(d, "build", "*.cpk")), key=os.path.getmtime)
    res = f"make exit code {rc}\n" + tail(out, 60)
    if rc == 0 and cpk: res += f"\n\npackage: {cpk[-1]}"
    if rc:
        import checkenv
        env, bad = checkenv.report()
        if bad: res += "\n\nThis PC is not ready:\n" + env
    return res, rc != 0


def t_package_info(cpk):
    rc, out = py("mkcpk.py", "--info", resolve(cpk, True))
    return out, rc != 0


def t_test(test_json, keep_log=False):
    p = resolve(test_json, True)
    if os.path.isdir(p): p = os.path.join(p, "test.json")
    args = [p] + (["--keep"] if keep_log else [])
    rc, out = py("docktest.py", *args, timeout=1800)
    out = re.sub(r'\n  "[^\n]*', "", out)           # drop the emulator's JSON status dumps
    return tail(out, 120), rc != 0


def t_test_all():
    rc, out = py("runtests.py", timeout=7200)
    return tail(out, 80), rc != 0


# ---------------------------------------------------------------- live emulator session
class Session:
    def __init__(self):
        self.e = self.radio = None
        self.fw = ""
        self.lock = threading.Lock()

    def need(self):
        if not self.e: raise RuntimeError("no emulator running: call emu_start first")

    def start(self, firmware=None, std_fonts=True):
        import docktest, cpkinstall
        self.close()
        if firmware: os.environ["DOCK_FIRMWARE"] = resolve(firmware, True)
        old = sys.stdout; sys.stdout = io.StringIO()            # nothing but JSON-RPC may reach stdout
        try:
            cli, fw = docktest.config()
            self.e = docktest.Emu(cli, fw)
        except SystemExit as x: raise RuntimeError(str(x))
        finally: sys.stdout = old
        self.radio = cpkinstall.Radio(link=docktest.EmuLink(self.e))
        self.fw = fw
        self.e.tool("emulator_run", seconds=1)
        self.radio.log_pos = 0
        fonts = docktest.put_std_fonts(self.e, self.radio) if std_fonts else "standard fonts not written"   # work31: as the Manager does
        ssb = docktest.put_ssb_patch(self.e, self.radio)
        if ssb: fonts += "; " + ssb
        return f"emulator running {os.path.basename(fw)}; {fonts}; Dock: {self.radio.summary()}"

    def close(self):
        if self.e:
            try: self.e.close()
            except Exception: pass
        self.e = self.radio = None

    def install(self, files, keep=True):
        self.need()
        files = files if isinstance(files, list) else [files]
        out, held = [], False
        for f in files:
            r = self.radio.install(open(resolve(f, True), "rb").read(), keep=keep, hold=len(files) > 1)
            held = r.get("held", False)
            if held: self.e.tool("emulator_run", seconds=1)
            else: self.e.tool("emulator_run", seconds=6); self.radio.log_pos = 0
            out.append(f"{os.path.basename(f)} at {r['addr']:#x} ({r['span'] // 1024} KB){' update: settings and data kept' if r['replaced'] else ''}")
        if len(files) > 1 and held:
            self.radio.restart(); self.e.tool("emulator_run", seconds=6); self.radio.log_pos = 0
        return "installed: " + "; ".join(out) + "\n" + self.log()

    def log(self):
        self.need()
        t = self.radio.log()
        return "log:\n" + (t.rstrip() if t.strip() else "(nothing new)")

    def shot(self, path=None):
        self.need()
        p = resolve(path) if path else os.path.join(tempfile.gettempdir(), "dock_mcp_screen.png")
        os.makedirs(os.path.dirname(p) or ".", exist_ok=True)
        self.e.tool("screenshot", path=p)
        return p


S = Session()


def emu_call(fn):
    with S.lock: return fn()


def t_emu_start(firmware=None, std_fonts=True): return emu_call(lambda: S.start(firmware, std_fonts))
def t_emu_stop(): return emu_call(lambda: (S.close(), "emulator stopped")[1])
def t_emu_install(files, keep_data=True): return emu_call(lambda: S.install(files, keep_data))


def t_emu_list():
    def f():
        S.need()
        s = S.radio.summary()
        rows = [f"{a['index']:2d} {a.get('name', '?'):16s} {a.get('kind', '?'):8s} v{a.get('version', '')} {a['span'] // 1024} KB "
                f"{a.get('entries', 0)} entries{'  ACTIVE' if a.get('active') else ''}" for a in S.radio.packages()]
        return f"{s['count']} packages, {s['free_kb']} of {s['total_kb']} KB free, running entry {s.get('running')}\n" + "\n".join(rows)
    return emu_call(f)


def t_emu_run(name, entry=0, seconds=2.0):
    def f():
        S.need()
        ok = S.radio.run(name, entry)
        S.e.tool("emulator_run", seconds=seconds)
        return ("started " if ok else "NOT started (name / entry?) ") + f"{name} entry {entry}\n" + S.log()
    return emu_call(f)


def t_emu_off(kind):
    return emu_call(lambda: (S.need(), f"{kind} off: {S.radio.off(kind)}\n" + (S.e.tool('emulator_run', seconds=1) and "") + S.log())[1])


def t_emu_stop_app():
    return emu_call(lambda: (S.need(), f"stop: {S.radio.stop()}\n" + (S.e.tool('emulator_run', seconds=1) and "") + S.log())[1])


def t_emu_delete(name):
    return emu_call(lambda: (S.need(), f"delete {name}: {S.radio.delete(name)}\n" + S.log())[1])


def t_emu_keys(keys, gap=0.3, hold=None):
    """keys: "UP UP MENU 1 2 3" (names separated by spaces); hold: seconds to hold the (single) key"""
    def f():
        S.need()
        names = keys.split() if isinstance(keys, str) else keys
        for k in names:
            k = {"*": "STAR", "#": "HASH"}.get(k, k.upper())
            if hold:
                S.e.tool("key", key=k, down=True); S.e.tool("emulator_run", seconds=float(hold)); S.e.tool("key", key=k, down=False)
                S.e.tool("emulator_run", seconds=0.3)
            else: S.e.tool("press_key", key=k, hold_seconds=0.12, run_seconds=float(gap))
        return f"pressed {' '.join(names)}\n" + S.log()
    return emu_call(f)


def t_emu_encoder(steps):
    return emu_call(lambda: (S.need(), S.e.tool("encoder", steps=int(steps), run_seconds=0.3), f"encoder {steps}\n" + S.log())[2])


def t_emu_wait(seconds=1.0):
    return emu_call(lambda: (S.need(), S.e.tool("emulator_run", seconds=float(seconds)), f"ran {seconds} s\n" + S.log())[2])


def t_emu_log(): return emu_call(S.log)


def t_emu_screenshot(path=None):
    p = emu_call(lambda: S.shot(path))
    data = base64.b64encode(open(p, "rb").read()).decode()
    return [{"type": "image", "data": data, "mimeType": "image/png"}, {"type": "text", "text": f"240 x 320 screen, saved to {p}"}]


def t_emu_tool(name, args=None):
    """any tool of the emulator (Rt950Cli --mcp): set_rf_signal, set_gps, set_broadcast_signal, aprs_receive, audio_set_rx ..."""
    return emu_call(lambda: (S.need(), S.e.tool(name, **(args or {})))[1])


# ---------------------------------------------------------------- voice packs (docs/VOICE_PACK.md)
def _vo(*args, timeout=600):
    rc, out = py("mkvoice.py", *args, timeout=timeout)
    if rc: raise RuntimeError(out)
    return out


def t_voice_prompts():
    r = _vo("prompts")
    return ("The 60 voice prompts of one language (index key English note). Translate each into short natural words of the new language; "
            "keep spelled abbreviations spelled (CTCSS, DCS, ANI). Then voice_template / voice_build." + chr(10) + chr(10) + r)


def t_voice_template(lang, folder=None):
    d = resolve(folder or "voice")
    os.makedirs(d, exist_ok=True)
    f = os.path.join(d, lang + ".json")
    return _vo("template", lang, "-o", f) + chr(10) + chr(10) + open(f, encoding="utf-8").read()


def t_voice_build(texts_json, out=None, engine=None, voice=None):
    j = resolve(texts_json, True)
    args = ["build", j]
    if out: args += ["-o", resolve(out)]
    if engine: args += ["--engine", engine]
    if voice: args += ["--voice", voice]
    return _vo(*args, timeout=900)


def t_voice_info(cvp): return _vo("info", resolve(cvp, True))


def t_voice_play(cvp, folder=None):
    d = resolve(folder or os.path.splitext(cvp)[0] + "_wav")
    return _vo("play", resolve(cvp, True), "-o", d)


# ---------------------------------------------------------------- tool table
def P(**kw): return kw
STR = {"type": "string"}; NUM = {"type": "number"}; INT = {"type": "integer"}; BOOL = {"type": "boolean"}
TOOLS_DEF = [
    ("kit_info", "Where this Dock kit lives (path, firmware, emulator) and whether this PC has every tool (Python, make, Arm gcc, .NET), with the fix for what is missing. Call this first.", {}, [], t_kit_info),
    ("docs_list", "List the SDK documents of the CEC Dock app kit (start here; then docs_read SDK_GUIDE).", {}, [], t_docs_list),
    ("docs_read", "Read a kit document (SDK_GUIDE, API_REFERENCE, COOKBOOK, TESTING, TROUBLESHOOTING, KEYS, VERSIONS, PUBLISHING, TX_RULES, SCREENS, EVENTS, POPUP, KEYBOARD, DATA_FILES, MAP_FORMAT, SSTV, PACKAGE_FORMAT, APP_MANUAL, VOICE_PACK, COMPAT, PC_AUDIO, REMOTE, README, RUST). Optional section: a heading word to read only that section.",
     P(name=STR, section=STR), ["name"], t_docs_read),
    ("api_search", "Search the API headers (sdk/include) for a function, type or constant; returns file:line: declaration with its comment.", P(query=STR, max_results=INT), ["query"], t_api_search),
    ("api_header", "The whole header of one API module (dock, sdk, gfx, radio, audio, tx, bcast, gps, uart, disk, codec, font, sat, ftx, wspr, aprs, sweep, sstv, math, sys, skin, key, types).", P(module=STR), ["module"], t_api_header),
    ("samples_list", "List the sample and app packages of the kit (kind, components, description).", {}, [], t_samples_list),
    ("sample_read", "Read a sample package (path like samples/hello): its file list, package.json, Makefile, main.c, test.json; or one file of it.", P(path=STR, file=STR), ["path"], t_sample_read),
    ("new_package", "Create a new package folder from a template that builds and passes its test at once. kind: app | skin | resident | input | popup.", P(folder=STR, name=STR, kind=STR), ["folder", "name"], t_new_package),
    ("build", "Build a package folder (make): compiler output, sizes and the .cpk path. clean=true rebuilds everything.", P(folder=STR, clean=BOOL), ["folder"], t_build),
    ("package_info", "What is inside a .cpk: components, entries, settings, sizes.", P(cpk=STR), ["cpk"], t_package_info),
    ("test", "Run a package's emulator test (test.json in the folder, or a test file): installs, drives keys, checks the log / screen. Steps are in docs/TESTING.md.", P(test_json=STR, keep_log=BOOL), ["test_json"], t_test),
    ("test_all", "Build and test every sample and app of the kit (slow: minutes).", {}, [], t_test_all),
    ("emu_start", "Start a live emulator with the Dock firmware (optional firmware .BTF path). Keeps running for the emu_* tools. Like a radio that has met the Manager, it gets the Dock's standard fonts (font->open_std) first; std_fonts=false starts without them.", P(firmware=STR, std_fonts=BOOL), [], t_emu_start),
    ("emu_install", "Install one or more .cpk files into the running emulator (several: one restart at the end).", P(files={"type": "array", "items": STR}, keep_data=BOOL), ["files"], t_emu_install),
    ("emu_list", "Packages installed in the emulator.", {}, [], t_emu_list),
    ("emu_run", "Start an entry of an installed package (skin / resident / keyboard packages: activate them).", P(name=STR, entry=INT, seconds=NUM), ["name"], t_emu_run),
    ("emu_keys", "Press keys: names separated by spaces - UP DOWN LEFT RIGHT MENU EXIT 0-9 STAR(*) HASH(#) SIDE_A SIDE_B VM AB PTT_A. hold=seconds holds the key.", P(keys=STR, gap=NUM, hold=NUM), ["keys"], t_emu_keys),
    ("emu_encoder", "Turn the encoder: steps > 0 clockwise.", P(steps=INT), ["steps"], t_emu_encoder),
    ("emu_wait", "Let the emulator run for some seconds.", P(seconds=NUM), [], t_emu_wait),
    ("emu_screenshot", "The radio's screen (240 x 320) as an image; optional path to keep the PNG.", P(path=STR), [], t_emu_screenshot),
    ("emu_log", "New lines of the Dock log (dk_log output of your package and the Dock's [dock] lines).", {}, [], t_emu_log),
    ("emu_off", "Switch the active skin / resident / input package off.", P(kind=STR), ["kind"], t_emu_off),
    ("emu_stop_app", "Stop the running app.", {}, [], t_emu_stop_app),
    ("emu_delete", "Delete a package from the emulator.", P(name=STR), ["name"], t_emu_delete),
    ("emu_tool", "Call any emulator tool (signals, GPS, audio): e.g. set_rf_signal {freq_mhz, level, ctcss_hz}, set_gps {lat, lon}, set_broadcast_signal.", P(name=STR, args={"type": "object"}), ["name"], t_emu_tool),
    ("emu_stop", "Stop the emulator.", {}, [], t_emu_stop),
    ("voice_prompts", "Voice packs: the 60 spoken prompts of a language (key, English text, note) - what a new language pack must say. Read docs VOICE_PACK first.", {}, [], t_voice_prompts),
    ("voice_template", "Voice packs: write <folder>/<lang>.json with every prompt key (English filled in) for you to translate; lang = ISO code like th, de, vi.", P(lang=STR, folder=STR), ["lang"], t_voice_template),
    ("voice_build", "Voice packs: speak the translated texts with a TTS engine (engine sapi = Windows voices offline, gtts = Google TTS online) and make the .cvp pack the Manager installs.", P(texts_json=STR, out=STR, engine=STR, voice=STR), ["texts_json"], t_voice_build),
    ("voice_info", "Voice packs: what is inside a .cvp (name, language, length of every prompt).", P(cvp=STR), ["cvp"], t_voice_info),
    ("voice_play", "Voice packs: decode a .cvp back to 60 WAV files (exactly what the radio will play) to listen before installing.", P(cvp=STR, folder=STR), ["cvp"], t_voice_play),
]
TOOL_MAP = {t[0]: t for t in TOOLS_DEF}


def tools_list():
    return {"tools": [{"name": n, "description": d, "inputSchema": {"type": "object", "properties": p, "required": r}} for n, d, p, r, _ in TOOLS_DEF]}


def tools_call(name, args):
    if name not in TOOL_MAP: return {"content": [{"type": "text", "text": f"unknown tool {name}"}], "isError": True}
    try:
        res = TOOL_MAP[name][4](**(args or {}))
        err = False
        if isinstance(res, tuple): res, err = res
        content = res if isinstance(res, list) else [{"type": "text", "text": str(res)}]
        return {"content": content, "isError": bool(err)}
    except TypeError as x:
        return {"content": [{"type": "text", "text": f"bad arguments: {x}"}], "isError": True}
    except Exception as x:
        return {"content": [{"type": "text", "text": f"{type(x).__name__}: {x}\n" + traceback.format_exc(limit=3)}], "isError": True}


INSTRUCTIONS = (
    "CEC Dock app kit at %s: write C packages (.cpk) for the RT-950 Pro radio running the Dock firmware. "
    "Workflow: kit_info (is this PC ready?) -> docs_read SDK_GUIDE -> samples_list / sample_read the closest sample -> "
    "new_package -> edit main.c (api_search for exact signatures) -> build -> test "
    "(or emu_start / emu_install / emu_run / emu_keys / emu_screenshot / emu_log to try it by hand). "
    "Rules: no malloc, never block, small stack, dk_log() what tests should check. "
    "Do not edit the SDK, firmware or emulator to hide an app bug. "
    "Voice packs for a new language: docs_read VOICE_PACK -> voice_prompts -> voice_template <lang> -> translate the JSON -> "
    "voice_build -> voice_info; the user installs the .cvp with the CEC RT-950 Manager (Voice page)."
) % KIT.replace("\\", "/")


def handle(msg):
    m, mid, params = msg.get("method"), msg.get("id"), msg.get("params") or {}
    if m == "initialize":
        return {"protocolVersion": params.get("protocolVersion", PROTOCOL), "capabilities": {"tools": {}},
                "serverInfo": {"name": "cec-dock", "version": VERSION}, "instructions": INSTRUCTIONS}
    if m == "tools/list": return tools_list()
    if m == "tools/call": return tools_call(params.get("name"), params.get("arguments"))
    if m == "ping": return {}
    if m in ("resources/list",): return {"resources": []}
    if m in ("prompts/list",): return {"prompts": []}
    if mid is None: return None                           # a notification
    raise LookupError(m)


def main():
    out = sys.stdout
    for line in sys.stdin:
        line = line.strip()
        if not line: continue
        try: msg = json.loads(line)
        except ValueError: continue
        mid = msg.get("id")
        try:
            r = handle(msg)
            if mid is None: continue
            resp = {"jsonrpc": "2.0", "id": mid, "result": r}
        except LookupError as x:
            if mid is None: continue
            resp = {"jsonrpc": "2.0", "id": mid, "error": {"code": -32601, "message": f"method not found: {x}"}}
        except Exception as x:
            if mid is None: continue
            resp = {"jsonrpc": "2.0", "id": mid, "error": {"code": -32603, "message": str(x)}}
        out.write(json.dumps(resp) + "\n"); out.flush()
    S.close()


if __name__ == "__main__":
    main()
