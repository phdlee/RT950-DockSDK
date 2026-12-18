"""
cpkinstall.py - manage the packages on a radio running the Dock, over the programming cable / Bluetooth (pyserial), and the
library docktest.py uses with an emulator link. The CEC RT-950 Manager does the same with a GUI.

    python -I cpkinstall.py list     COM5
    python -I cpkinstall.py install  COM5 build/hello.cpk [more.cpk ...]   (same name = update: its settings and data are kept;
                                                                  several packages: the radio restarts once, at the end)
    python -I cpkinstall.py delete   COM5 Hello
    python -I cpkinstall.py run      COM5 Hello [entry]          (skin / resident / keyboard packages: activate, or switch off)
    python -I cpkinstall.py stop     COM5
    python -I cpkinstall.py log      COM5
    python -I cpkinstall.py off      COM5 skin|resident|input    (switch the active one off)

Protocol (docs/PACKAGE_FORMAT.md section 6): FT-817 CAT extension commands 0xDB (read) / 0xDC (write) on the Dock's
extension address space (0x2100 pool summary, 0x2110 + 16 n directory, 0x3010 allocation, 0x3020 / 0x3021 selection,
13131 commands, 0x27F0 / 0x2800 log, 0x3000 + 0x4000 SPI read window) and the CPS "A5" data mode to write the SPI flash
(the radio restarts afterwards).
"""
import struct, sys, time, zlib

SEC = 0x1000
KIND = {0: "app", 1: "skin", 2: "resident", 3: "input", 4: "popup"}
CPK_MAGIC = 0x314B5043


def crc16(d, c=0):
    for x in d:
        c ^= x << 8
        for _ in range(8): c = ((c << 1) ^ 0x1021) & 0xFFFF if c & 0x8000 else (c << 1) & 0xFFFF
    return c


def al(v): return (v + SEC - 1) // SEC * SEC


def cpk_meta(b):
    """the header fields of a package (bytes of at least 256)"""
    s = lambda o, n: b[o:o + n].split(b"\0")[0].decode(errors="replace")
    magic, hv, dapi, size = struct.unpack_from("<IHHI", b, 0)
    kind, role, cfgb, dkb, perms = struct.unpack_from("<HHHHI", b, 120)
    nc, ne, ns, fl = struct.unpack_from("<BBBB", b, 132)
    return {"magic_ok": magic == CPK_MAGIC, "name": s(16, 16), "version": s(32, 8), "author": s(40, 16), "desc": s(56, 64), "dock_api": dapi,
            "size": size, "kind_code": kind, "kind": KIND.get(kind, "?"), "role": role, "cfg_bytes": cfgb, "data_kb": dkb, "perms": perms,
            "components": nc, "entries": ne, "settings": ns, "autostart": bool(fl & 1)}


def span_of(m): return al(m["size"]) + (SEC if m["cfg_bytes"] else 0) + m["data_kb"] * 1024


class Radio:
    def __init__(self, port=None, baud=115200, link=None):
        if link: self.s = link
        else:
            import serial
            self.s = serial.Serial(port, baud, timeout=0.05)
        self.log_pos = None

    # ---- transport ----
    def xfer(self, data, n, timeout=1.0):
        self.s.reset_input_buffer(); self.s.write(data)
        out, t0 = b"", time.time()
        while len(out) < n and time.time() - t0 < timeout: out += self.s.read(n - len(out))
        return out

    def cat(self, p, cmd, n, timeout=0.8): return self.xfer(bytes(p) + bytes([cmd]), n, timeout)

    def ext_read(self, addr, n):
        out = b""
        while n > 0:
            k = min(n, 256)
            r = self.cat([addr & 255, addr >> 8, k & 255, k >> 8], 0xDB, k + 3, 1 + k / 100)
            if len(r) < k + 3 or r[0] != 2 or (sum(r[:k + 1]) & 255) != r[k + 1]: raise IOError("no CAT answer (Dock firmware?)")
            out += r[1:k + 1]; addr += k; n -= k
        return out

    def ext_write(self, addr, v):
        a0, a1 = addr & 255, addr >> 8
        return self.cat([a0, a1, v, (a0 + a1 + v) & 255], 0xDC, 2, 3.0) == b"\x77\x00"

    def cmd(self, v): return self.ext_write(13131, v)

    def spi_read(self, addr, n):
        out = b""
        while n > 0:
            for k in range(3): self.ext_write(0x3000 + k, (addr >> (8 * k)) & 255)
            k = min(n, 0x4000)
            out += self.ext_read(0x4000, k); addr += k; n -= k
        return out

    # ---- directory ----
    def ident(self): return self.ext_read(0x1000, 40).split(b"\0")[0].decode(errors="replace")

    def summary(self):
        b = self.ext_read(0x2100, 16)
        return {"count": b[0], "max": b[1], "free_kb": b[2] | b[3] << 8, "total_kb": b[4] | b[5] << 8, "dock": b[6],
                "running": b[7] if b[7] != 255 else -1, "reserved_kb": b[8] | b[9] << 8, "is_dock": b[10] == 0xD0,
                "running_entry": b[11] if b[11] != 255 else -1}

    def packages(self):
        out = []
        n = self.summary()["count"]
        for i in range(n):
            e = self.ext_read(0x2110 + 16 * i, 16)
            st, reg, act = e[0] & 15, e[2], e[3]
            addr, size, span = struct.unpack_from("<III", e, 4)
            d = {"index": i, "state": "live" if st == 1 else "damaged", "active": bool(act), "addr": addr, "size": size, "span": span, "region": reg}
            if st == 1: d.update(cpk_meta(self.spi_read(addr, 256)))
            out.append(d)
        return out

    def find(self, name):
        for a in self.packages():
            if a.get("name", "").lower() == name.lower(): return a
        return None

    def select(self, idx, entry=0): return self.ext_write(0x3020, idx) and (entry == 0 or self.ext_write(0x3021, entry))

    def alloc(self, nbytes):
        kb = (nbytes + 1023) // 1024
        self.ext_write(0x3010, kb & 255); self.ext_write(0x3011, kb >> 8)
        a = struct.unpack("<I", self.ext_read(0x3014, 4))[0]
        return a or None

    # ---- A5 data mode ----
    def a5(self, cmd, seq, payload=b"", wait=1.0):
        body = bytes([cmd, seq >> 8, seq & 255, len(payload) >> 8, len(payload) & 255]) + payload
        c = crc16(body)
        r = self.xfer(b"\xA5" + body + bytes([c >> 8, c & 255]), 9, wait)
        return len(r) >= 7 and r[6] == 0x59

    def a5_write(self, addr, data, erase_bytes, progress=None):
        ok = self.a5(3, 0, struct.pack("<I", addr))
        for sec in range(erase_bytes // SEC):     # A5 erase kind 2 counts in 256 byte steps (OEM quirk): one command per sector, count 1
            ok = ok and self.a5(4, 2, struct.pack("<I", addr + sec * SEC) + bytes([0, 1]), 3.0)
        if not ok: raise IOError(f"erase/address refused at {addr:#x}")
        for seq, off in enumerate(range(0, len(data), 0x400)):
            if not self.a5(0x57, seq, data[off:off + 0x400]): raise IOError(f"write refused at {addr + off:#x}")
            if progress: progress(off + 0x400, len(data))

    def a5_enter(self):
        if self.xfer(b"PROGRAMBT9000U", 1)[-1:] != b"\x06": raise IOError("no answer to PROGRAM")
        self.s.write(b"D"); time.sleep(0.2); self.s.reset_input_buffer()
        if not self.a5(2, 0): raise IOError("A5 mode refused")

    def a5_leave(self):
        e = bytes([6, 0, 0, 0, 0]); c = crc16(e)
        self.s.write(b"\xA5" + e + bytes([c >> 8, c & 255]))      # the radio restarts

    # ---- operations ----
    def install(self, pkg, keep=True, progress=None, hold=False):
        """hold: no restart after this package (CAT 0x48, the Dock rescans its packages instead); call restart() after the last one"""
        m = cpk_meta(pkg)
        if not m["magic_ok"]: raise IOError("not a Dock package (CPK1)")
        if zlib.crc32(pkg[:12] + b"\0\0\0\0" + pkg[16:m["size"]]) & 0xFFFFFFFF != struct.unpack_from("<I", pkg, 12)[0]: raise IOError("package CRC error")
        if self.summary()["running"] >= 0: self.cmd(0x45); time.sleep(1.0)
        keep_cfg, keep_data = b"", b""
        old = self.find(m["name"])
        if old:
            if keep:                                    # update: the settings sector and the data area of the old version move over
                tail = al(old["size"])
                if old["cfg_bytes"]: keep_cfg = self.spi_read(old["addr"] + tail, SEC); tail += SEC
                if old["data_kb"]: keep_data = self.spi_read(old["addr"] + tail, old["data_kb"] * 1024)
            self.select(old["index"])
            if not self.cmd(0x44): raise IOError("old version could not be deleted (running?)")
        if m["role"]:                                   # one package per role
            for o in sorted((x for x in self.packages() if x.get("role") == m["role"] and x.get("kind_code") == m["kind_code"]), key=lambda x: -x["index"]):
                self.select(o["index"])
                if not self.cmd(0x44): raise IOError(f"{o.get('name')} (same role) could not be deleted")
        span = span_of(m)
        addr = self.alloc(span)
        if not addr: raise IOError(f"no free space for {span // 1024} KB")
        held = hold and self.cmd(0x48)
        self.a5_enter()
        self.a5_write(addr, pkg[:m["size"]], span, progress)       # erases the package, the settings sector and the data area
        tail = al(m["size"])
        if m["cfg_bytes"]:
            if keep_cfg and any(b != 0xFF for b in keep_cfg): self.a5_write(addr + tail, keep_cfg, 0)
            tail += SEC
        if m["data_kb"] and keep_data:
            d = keep_data[:m["data_kb"] * 1024]
            if any(b != 0xFF for b in d): self.a5_write(addr + tail, d, 0)
        self.a5_leave()
        if held: time.sleep(1.5)                        # back to the radio, packages rescanned
        return {"addr": addr, "span": span, "replaced": bool(old), "kept_cfg": bool(keep_cfg), "kept_data": len(keep_data), "held": held}

    # ---- the radio's settings tree over CAT (Dock: 0x3030 path, 0x3034 depth, 0x3035 option, 0x3040 node, 0x3080 label, 0x3036 set) ----
    def _node(self, path):
        for i in range(4): self.ext_write(0x3030 + i, path[i] if i < len(path) else 0)
        self.ext_write(0x3034, len(path))
        b = self.ext_read(0x3040, 52)
        if b[24] == 0xFF: return None
        s = lambda o: b[o:o + 24].split(b"\0")[0].decode("latin-1").strip()
        return {"name": s(0), "type": b[24], "n": b[25], "cur": b[26], "label": s(28)}

    def _options(self, n):
        o = []
        for i in range(min(n, 64)):
            self.ext_write(0x3035, i)
            o.append(self.ext_read(0x3080, 24).split(b"\0")[0].decode("latin-1").strip())
        return o

    def find_setting(self, name, path=(), depth=0):
        """the path of the first menu item whose name contains `name` (any case), depth <= 3"""
        nd = self._node(list(path))
        if nd is None: return None
        hit = bool(path) and name.lower().replace(" ", "") in nd["name"].lower().replace(" ", "")
        if hit and nd["type"] != 0: return list(path)
        if nd["type"] != 0 or depth >= 3: return list(path) if hit else None
        if hit:                                     # a submenu of the same name ("GPS" > "GPS"): an option inside it first
            for i in range(nd["n"]):
                c = self._node(list(path) + [i])
                if c and c["type"] != 0 and name.lower().replace(" ", "") in c["name"].lower().replace(" ", ""): return list(path) + [i]
            return list(path)
        for i in range(nd["n"]):
            r = self.find_setting(name, tuple(path) + (i,), depth + 1)
            if r: return r
        return None

    def get_setting(self, name):
        p = self.find_setting(name)
        return None if p is None else self._node(p)["label"]

    def set_setting(self, name, value):
        """choose `value` (an option label, any case / spaces) for the setting `name`; returns the new label"""
        p = self.find_setting(name)
        if p is None: raise IOError(f"no setting {name}")
        nd = self._node(p)
        opts = self._options(nd["n"])
        norm = lambda s: s.lower().replace(" ", "")
        i = next((k for k, o in enumerate(opts) if norm(o) == norm(value)), None)
        if i is None: i = next((k for k, o in enumerate(opts) if norm(o).startswith(norm(value))), None)
        if i is None: raise IOError(f"{nd['name']}: {value} is not one of {opts}")
        if not self.ext_write(0x3036, i): raise IOError(f"the radio refused {nd['name']} = {opts[i]}")
        return opts[i]

    def restart(self):
        try: self.ext_write(13131, 0x51)                # no answer: it restarts at once
        except Exception: pass

    def delete(self, name):
        a = self.find(name)
        return bool(a) and self.select(a["index"]) and self.cmd(0x44)

    def run(self, name, entry=0):
        a = self.find(name)
        if not a: return False
        if a["kind"] not in ("app", "popup") and entry == 0: return self.select(a["index"]) and self.cmd(0x4B)    # activate / switch off
        return self.select(a["index"], entry) and self.cmd(0x58)

    def stop(self): return self.cmd(0x45)
    def off(self, kind): return self.cmd({"skin": 0x46, "resident": 0x4F, "input": 0x4E}[kind])

    def log(self):
        total = struct.unpack("<I", self.ext_read(0x27F0, 4))[0]
        if self.log_pos is not None and self.log_pos > total: self.log_pos = 0
        start = self.log_pos if self.log_pos is not None else max(0, total - 512)
        start = max(start, total - 512)
        n = total - start
        txt = b""
        while n > 0:
            off = start % 512
            k = min(n, 256, 512 - off)
            txt += self.ext_read(0x2800 + off, k); start += k; n -= k
        self.log_pos = total
        return txt.decode(errors="replace")


def main():
    if len(sys.argv) < 3: print(__doc__); return
    op, port = sys.argv[1], sys.argv[2]
    r = Radio(port)
    if op == "list":
        s = r.summary()
        print(f"{r.ident()}: {s['count']}/{s['max']} packages, free {s['free_kb']} / {s['total_kb']} KB, Dock {s['dock']}")
        for a in r.packages():
            print(f"  {a['index']:2d} {a.get('name', '?'):16s} v{a.get('version', ''):6s} {a['span'] // 1024:3d} KB {a.get('kind', '?'):8s} "
                  f"{a.get('entries', 0)} entries {a.get('settings', 0)} settings @{a['addr']:06X} {a['state']}{'  ACTIVE' if a['active'] else ''}")
    elif op == "install":
        files = sys.argv[3:]
        held = False
        for k, f in enumerate(files):
            if k and not held: time.sleep(7)            # the radio restarted after the previous one
            print(f"{f}:")
            res = r.install(open(f, "rb").read(), progress=lambda d, t: print(f"\r  {min(d, t)} / {t} B", end="", flush=True), hold=len(files) > 1)
            held = res["held"]
            print(f"\n  installed at {res['addr']:#08x} ({res['span'] // 1024} KB){', update (settings / data kept)' if res['replaced'] else ''}")
        if held: r.restart()
        print("the radio restarts")
    elif op == "delete": print("deleted" if r.delete(sys.argv[3]) else "not found / refused")
    elif op == "run": print("ok" if r.run(sys.argv[3], int(sys.argv[4]) if len(sys.argv) > 4 else 0) else "not found")
    elif op == "stop": print("ok" if r.stop() else "no answer")
    elif op == "off": print("ok" if r.off(sys.argv[3]) else "no answer")
    elif op == "log": print(r.log(), end="")
    else: print(__doc__)


if __name__ == "__main__":
    main()
