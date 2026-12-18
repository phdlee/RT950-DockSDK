"""
docktest.py - automated package test in the RT-950 emulator (build -> install -> run -> drive -> check), for the Dock.

    python -I sdk/tools/docktest.py samples/hello/test.json            (exit code 0 = all checks passed)
    python -I sdk/tools/docktest.py samples/hello/test.json --keep     (print the whole log at the end)

The emulator (Rt950Cli --mcp) and the firmware are the kit's own (emulator/, firmware/); others: DOCK_EMU, DOCK_FIRMWARE or dock.json.
Everything goes through the radio's own interfaces: keys, the programming cable UART (install / run / log with
cpkinstall.Radio over an emulator link), RF / GPS signals. A test file is a JSON list of steps (paths relative to it):

  {"install": "build/hello.cpk"}                       install (same name = update, settings / data kept); "keep": false
  {"install": ["a.cpk", "b.cpk"]}                      batch: no restart between the packages, one at the end
  {"run": "Hello", "entry": 1, "seconds": 2}           start an entry (CAT); skin / resident / input packages: activate
  {"activate": "Night Skin"}                           = run with entry 0 for a resident kind
  {"off": "skin"}                                      skin | resident | input off
  {"stop": true}                                       stop the running app
  {"delete": "Hello"}
  {"press": "UP", "times": 3, "gap": 0.3}              UP DOWN LEFT RIGHT MENU EXIT 0-9 STAR HASH SIDE_A SIDE_B PTT_A VM AB
  {"hold": "EXIT", "seconds": 2}                       hold a key (EXIT held = forced quit)
  {"encoder": 3}
  {"wait": 1.5}
  {"expect_log": "counter=3"}                          the log since the previous expect_log contains this (regex)
  {"expect_no_log": "error"}
  {"wait_log": "slot \\d+", "timeout": 20}
  {"expect_running": true}                             a package app runs (false: a Dock screen)
  {"expect_pkg": {"name": "Hello", "entries": 3}}      installed, with these properties (cpkinstall.cpk_meta keys, "active")
  {"expect_not_installed": "Hello"}
  {"expect_spi": {"addr": "pkg:Hello+cfg", "hex": "43564150"}}   SPI bytes (pkg:<name>+cfg / +data / +0 = its sectors)
  {"expect_stack_free_min": 1024}                      the Dock's stack never used since boot >= N bytes
  {"screenshot": "shots/hello.png"}
  {"expect_pixel": {"x": 10, "y": 60, "rgb": "#FFFFFF", "within": 1.5}}   within: look again for up to n s (a blinking mark)
  {"tool": "<mcp tool>", "args": {...}, "expect": "regex"}
  {"setting": "Main Mode", "value": "CW"}              set a radio setting (its menu item name) over CAT
  {"disk0": {"file": "sats.tle", "name": "sats.tle", "type": 5}}   a data file into disk0 (kept if the name exists); audio: "type": 1, "param": kbit/s, "rate": 8000
  {"expect_setting": "Main Mode", "value": "CW"}
  {"std_fonts": false}                                 anywhere in the list: start WITHOUT the standard fonts (by default the test first
                                                       writes sdk/fonts/stdfonts.bin to 0x038000 over A5, as the Manager does on connecting)
  {"spi_write": {"addr": "0x0B6000", "file": "vmap.bin"}}  write a file into the SPI flash (the A5 data session the PC tools use; the
                                                       radio restarts - wait for it) - e.g. the vector map the Manager writes
"""
import glob, json, os, re, struct, subprocess, sys, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cpkinstall

HERE = os.path.dirname(os.path.abspath(__file__))
SDK = os.path.dirname(HERE)
ROOT = os.path.dirname(SDK)


def config():
    """emulator + firmware: environment (DOCK_EMU, DOCK_FIRMWARE), then <kit>/dock.json, then the kit's own folders
    (emulator/Rt950Cli.exe, firmware/*.BTF)"""
    cfg = {}
    for p in (os.path.join(ROOT, "dock.json"), os.path.join(SDK, "emulator.json")):
        if os.path.exists(p): cfg = json.load(open(p, encoding="utf-8")); break
    cands = [os.environ.get("DOCK_EMU"), cfg.get("emulator") or cfg.get("cli"), os.path.join(ROOT, "emulator", "Rt950Cli.exe")]
    cli = next((c for c in cands if c and os.path.exists(c)), cands[-1])
    fws = [os.environ.get("DOCK_FIRMWARE"), cfg.get("firmware")] + sorted(glob.glob(os.path.join(ROOT, "firmware", "*.BTF")), key=os.path.getmtime, reverse=True)
    fw = next((f for f in fws if f and os.path.exists(f)), None)
    if not fw: sys.exit("no Dock firmware: put CECRT950ProBase.BTF into <kit>/firmware or set DOCK_FIRMWARE")
    return cli, fw


class Emu:
    def __init__(self, cli, fw):
        if not os.path.exists(cli): sys.exit(f"emulator not found: {cli}")
        self.p = subprocess.Popen([cli, "--mcp", "--no-persist"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8")
        self.n = 0
        self.call("initialize", {"protocolVersion": "2024-11-05", "capabilities": {}, "clientInfo": {"name": "docktest", "version": "1"}})
        self.p.stdin.write('{"jsonrpc":"2.0","method":"notifications/initialized"}\n'); self.p.stdin.flush()
        st = json.loads(self.tool("emulator_load", firmware=fw, persist=False, run_seconds=5))
        if st.get("state") != "RUN": sys.exit(f"firmware did not start: {st}")

    def call(self, method, params):
        self.n += 1
        self.p.stdin.write(json.dumps({"jsonrpc": "2.0", "id": self.n, "method": method, "params": params}) + "\n"); self.p.stdin.flush()
        r = json.loads(self.p.stdout.readline())
        if "error" in r: raise RuntimeError(r["error"])
        return r["result"]

    def tool(self, tname, **a):
        r = self.call("tools/call", {"name": tname, "arguments": a})
        t = "\n".join(c.get("text", "") for c in r["content"] if c["type"] == "text")
        if r.get("isError"): raise RuntimeError(f"{tname}: {t}")
        return t

    def close(self): self.p.kill()


class EmuLink:
    """a pyserial-like port on the emulator's programming cable UART (port 3); reading advances emulated time"""
    def __init__(self, emu, port=3): self.e, self.port, self.buf = emu, port, bytearray()

    def _pull(self):
        r = json.loads(self.e.tool("uart_read", port=self.port))
        if r.get("hex"): self.buf += bytes.fromhex(r["hex"])

    def write(self, b):
        for i in range(0, len(b), 1100): self.e.tool("uart_send", port=self.port, hex=bytes(b[i:i + 1100]).hex())

    def read(self, n):
        self._pull()
        if not self.buf:
            self.e.tool("emulator_run", seconds=0.02); self._pull()
        out = bytes(self.buf[:n]); del self.buf[:n]
        return out

    def reset_input_buffer(self): self._pull(); self.buf.clear()


STD_FONTS_ADDR = 0x038000
STD_FONTS_FILE = os.path.join(SDK, "fonts", "stdfonts.bin")


def put_std_fonts(e, radio):
    """work31: what the Manager does on connecting a Dock radio - the standard fonts (font->open_std) into SPI 0x038000 when they are
    missing or another set, through the radio's own A5 data session (the radio restarts). The emulator starts with a blank SPI
    flash (--no-persist), a radio that never met the Manager: without this every app that follows the SDK shows no text.
    Returns a short status text."""
    if not os.path.exists(STD_FONTS_FILE): return "no sdk/fonts/stdfonts.bin"
    if "Dock" not in radio.ident(): return "not a Dock firmware"
    img = open(STD_FONTS_FILE, "rb").read()
    if radio.spi_read(STD_FONTS_ADDR, 16) == img[:16]: return "standard fonts present"
    radio.a5_enter(); radio.a5_write(STD_FONTS_ADDR, img, (len(img) + 0xFFF) & ~0xFFF); radio.a5_leave()
    e.tool("emulator_run", seconds=6); radio.log_pos = 0
    return f"standard fonts written ({len(img)} bytes at {STD_FONTS_ADDR:#08x})"


SSB_ADDR = 0x2F0000


def put_ssb_patch(e, radio):
    """the Si4732 SSB patch (bcast SSB / CW modes), as the Manager writes it: only when firmware/*.cecpatch is there (docs/TESTING.md) and
    the radio does not have it. Without it bcast->ssb_ready() is false and the receiver stays in AM / FM."""
    f = sorted(glob.glob(os.path.join(ROOT, "firmware", "*.cecpatch")))
    if not f or "Dock" not in radio.ident(): return ""
    img = open(f[0], "rb").read()
    if img[:4] != b"SSBP": return f"{os.path.basename(f[0])}: not an SSB patch"
    if radio.spi_read(SSB_ADDR, 32) == img[:32]: return "SSB patch present"
    radio.a5_enter(); radio.a5_write(SSB_ADDR, img, (len(img) + 0xFFF) & ~0xFFF); radio.a5_leave()
    e.tool("emulator_run", seconds=6); radio.log_pos = 0
    return f"SSB patch written ({len(img)} bytes at {SSB_ADDR:#08x})"


def run_test(path, keep=False):
    steps = json.load(open(path, encoding="utf-8"))
    base = os.path.dirname(os.path.abspath(path))
    cli, fw = config()
    print(f"== {path}  (firmware {os.path.basename(fw)})")
    e = Emu(cli, fw)
    radio = cpkinstall.Radio(link=EmuLink(e))
    fails, log = 0, ""
    if {"std_fonts": False} in steps or os.environ.get("DOCKTEST_NO_STDFONTS"): print("  standard fonts: not written (this test wants a radio without them)")
    else: print("  " + put_std_fonts(e, radio), flush=True)
    ssb = put_ssb_patch(e, radio)
    if ssb: print("  " + ssb, flush=True)

    def check(ok, what, detail=""):
        nonlocal fails
        print(f"  [{'PASS' if ok else 'FAIL'}] {what}" + (f"  ({detail})" if detail != "" else ""), flush=True)
        if not ok: fails += 1

    def more_log():
        nonlocal log
        new = radio.log()                      # the Dock log ring over CAT (0x27F0 / 0x2800)
        if new and os.environ.get("DOCKTEST_ECHO"): print("    | " + new.rstrip().replace("\n", "\n    | "), flush=True)
        log += new
        return log

    def pkg_addr(spec):
        m = re.fullmatch(r"pkg:(.+?)\+(cfg|data|\d+)", spec)
        if not m: return int(spec, 0)
        a = radio.find(m.group(1))
        if not a: raise RuntimeError(f"{m.group(1)} not installed")
        tail = cpkinstall.al(a["size"])
        if m.group(2) == "cfg": return a["addr"] + tail
        if m.group(2) == "data": return a["addr"] + tail + (cpkinstall.SEC if a["cfg_bytes"] else 0)
        return a["addr"] + int(m.group(2))

    try:
        for st in steps:
            if "disk0" in st:                                        # a data file into disk0 (sats.tle, satinfo.db ...)
                d = st["disk0"]
                import disk0put
                r = disk0put.put(radio, open(os.path.join(base, d["file"]), "rb").read(), d.get("name", os.path.basename(d["file"])), int(d.get("type", 2)),
                                 int(d.get("param", 0)), int(d.get("rate", 0)))
                if r.startswith("ok"): e.tool("emulator_run", seconds=6); radio.log_pos = 0
                check(r.startswith("ok") or r == "exists", f"disk0 {d.get('name', d['file'])}", r)
            elif "install" in st:
                files = st["install"] if isinstance(st["install"], list) else [st["install"]]
                many = len(files) > 1
                for f in files:
                    r = radio.install(open(os.path.join(base, f), "rb").read(), keep=st.get("keep", True), hold=many)
                    if r.get("held"): e.tool("emulator_run", seconds=1)       # batch: no restart, the Dock rescans its packages
                    else: e.tool("emulator_run", seconds=6); radio.log_pos = 0  # the radio restarts after the A5 session
                    check(True, f"install {f}", f"at {r['addr']:#x}, {r['span'] // 1024} KB{', update' if r['replaced'] else ''}{', no restart' if r.get('held') else ''}")
                if many and r.get("held"):
                    radio.restart(); e.tool("emulator_run", seconds=6); radio.log_pos = 0    # one restart at the end
            elif "run" in st or "activate" in st:
                name = st.get("run") or st.get("activate")
                ok = radio.run(name, st.get("entry", 0))
                e.tool("emulator_run", seconds=st.get("seconds", 2))
                check(ok, f"{'run' if 'run' in st else 'activate'} {name}" + (f" entry {st['entry']}" if st.get("entry") else ""))
            elif "off" in st: check(radio.off(st["off"]), f"{st['off']} off"); e.tool("emulator_run", seconds=1)
            elif "setting" in st:
                try: v = radio.set_setting(st["setting"], st["value"]); ok = True
                except IOError as x: v = str(x); ok = False
                e.tool("emulator_run", seconds=st.get("seconds", 0.5))
                check(ok, f"setting {st['setting']} = {st['value']}", v)
            elif "expect_setting" in st:
                v = radio.get_setting(st["expect_setting"])
                check(v is not None and v.lower().replace(" ", "") == str(st["value"]).lower().replace(" ", ""), f"setting {st['expect_setting']} is {st['value']}", v)
            elif "stop" in st: check(radio.stop(), "stop"); e.tool("emulator_run", seconds=1)
            elif "delete" in st: check(radio.delete(st["delete"]), f"delete {st['delete']}"); e.tool("emulator_run", seconds=0.5)
            elif "press" in st:
                for _ in range(st.get("times", 1)): e.tool("press_key", key=st["press"], hold_seconds=0.12, run_seconds=st.get("gap", 0.3))
            elif "hold" in st:
                e.tool("key", key=st["hold"], down=True); e.tool("emulator_run", seconds=st.get("seconds", 2.0)); e.tool("key", key=st["hold"], down=False)
                e.tool("emulator_run", seconds=0.5)
            elif "encoder" in st: e.tool("encoder", steps=st["encoder"], run_seconds=0.3)
            elif "wait" in st: e.tool("emulator_run", seconds=st["wait"])
            elif "expect_log" in st:
                txt = more_log()
                mm = re.search(st["expect_log"], txt)
                check(mm is not None, f"log has /{st['expect_log']}/", "" if mm else txt[-240:].replace("\n", " | "))
                if mm: log = txt[mm.end():]
            elif "expect_no_log" in st:
                txt = more_log()
                check(re.search(st["expect_no_log"], txt) is None, f"log has no /{st['expect_no_log']}/")
            elif "wait_log" in st:
                pat, t_end, t, mm = st["wait_log"], st.get("timeout", 20.0), 0.0, None
                while True:
                    txt = more_log(); mm = re.search(pat, txt)
                    if mm or t >= t_end: break
                    e.tool("emulator_run", seconds=0.25); t += 0.25
                check(mm is not None, f"log reached /{pat}/ within {t_end} s", f"after {t:.2f} s" if mm else txt[-200:].replace("\n", " | "))
                if mm: log = txt[mm.end():]
            elif "expect_running" in st:
                s = radio.summary()
                check((s["running"] >= 0) == st["expect_running"], f"app running = {st['expect_running']}", s["running"])
            elif "expect_pkg" in st:
                want = st["expect_pkg"]; a = radio.find(want["name"])
                ok = a is not None and all(a.get(k) == v for k, v in want.items() if k != "name")
                check(ok, f"installed {want}", {k: a.get(k) for k in want} if a else "missing")
            elif "expect_not_installed" in st: check(radio.find(st["expect_not_installed"]) is None, f"{st['expect_not_installed']} not installed")
            elif "expect_stack_free_min" in st:
                b = radio.ext_read(0x200A, 2); free = b[0] | b[1] << 8
                check(free >= st["expect_stack_free_min"], f"Dock stack never used >= {st['expect_stack_free_min']} B", free)
            elif "expect_spi" in st:
                q = st["expect_spi"]; a = pkg_addr(q["addr"]); want = bytes.fromhex(q["hex"])
                got = radio.spi_read(a, len(want))
                check(got == want, f"SPI {q['addr']} = {q['hex']}", got.hex())
            elif "screenshot" in st:
                p = os.path.join(base, st["screenshot"]); os.makedirs(os.path.dirname(p) or ".", exist_ok=True)
                e.tool("screenshot", path=p); print(f"  screenshot {p}")
            elif "expect_pixel" in st:
                from PIL import Image
                q = st["expect_pixel"]; p = os.path.join(base, "build", "_pixel.png"); os.makedirs(os.path.dirname(p), exist_ok=True)
                w = q["rgb"].lstrip("#"); want = tuple(int(w[i:i + 2], 16) for i in (0, 2, 4))
                t_end = time.time() + float(q.get("within", 0))      # "within": look again until then (a blinking mark)
                while True:
                    e.tool("screenshot", path=p)
                    got = Image.open(p).convert("RGB").getpixel((q["x"], q["y"]))
                    ok = all(abs(a - b) <= 8 for a, b in zip(got, want))
                    if ok or time.time() >= t_end: break
                    e.tool("emulator_run", seconds=0.1)
                check(ok, f"pixel ({q['x']},{q['y']}) = {q['rgb']}", got)
            elif "spi_write" in st:
                q = st["spi_write"]; a = int(str(q["addr"]), 0); fn = q["file"]
                data = open(fn if os.path.isabs(fn) else os.path.join(base, fn), "rb").read()
                try:
                    radio.a5_enter(); radio.a5_write(a, data, (len(data) + 0xFFF) & ~0xFFF); radio.a5_leave(); ok = True
                except Exception as ex: ok = False; print("  spi_write:", ex)
                e.tool("emulator_run", seconds=st.get("restart", 6))
                check(ok, f"spi_write {len(data)} bytes at {a:#x}")
            elif "tool" in st:
                args = dict(st.get("args", {}))
                for k in ("wav", "path"):
                    if isinstance(args.get(k), str) and args[k] and not os.path.isabs(args[k]): args[k] = os.path.join(base, args[k])
                out = e.tool(st["tool"], **args)
                print("  " + out[:300].replace("\n", " "))
                if "expect" in st: check(re.search(st["expect"], out) is not None, f"{st['tool']} result matches /{st['expect']}/", out[:200])
            elif "std_fonts" in st: pass                             # handled before the first step (put_std_fonts)
            else: check(False, f"unknown step {st}")
        s = json.loads(e.tool("emulator_status"))
        check(not s.get("fault"), "no CPU fault", s.get("fault") or "")
        if keep: print("---- log ----\n" + log + more_log())
    finally:
        e.close()
    print(f"== {'ALL PASSED' if not fails else f'{fails} FAILED'}")
    return fails


if __name__ == "__main__":
    if len(sys.argv) < 2: print(__doc__); sys.exit(2)
    sys.exit(1 if run_test(sys.argv[1], "--keep" in sys.argv) else 0)
