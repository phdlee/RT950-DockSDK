"""voxextra.py - the Dock's extra voice prompts (work14): ids 0x9D..0x9F after the radio's shared sounds (0x88..0x9C: 0x91.. are the KEY BEEPS), in free space of the voice
area (SPI 0x200000..0x270FFF: index 0x200000 + 8 * (id - 0x10) = {u32 length, u32 offset from 0x180000}, header 0x200700, clips).
0x9D = "Satellite pass" (the Dock says it when a reserved satellite comes); 0x9E, 0x9F = reserved. An id whose index entry is in
use is refused (2026-12-01: 0x91 was taken for "Satellite pass" and replaced the key beep; clips 0x9A / 0x9B lie past 0x271000).

    python -I voxextra.py COM55 report                      the voice area: clips, used, the free gaps, the extra prompts
    python -I voxextra.py COM55 add [--voice Zira] [--text "Satellite pass."] [--id 0x9D]
    python -I voxextra.py COM55 remove --id 0x9D            the index entry blanked (the clip stays, unused)

Before every write the whole voice area is saved (voxbackup_<time>.bin, 0x200000..0x270FFF) - the Manager's Voice page can put a
voice backup back. Sectors are read, patched and written whole (the clips around stay). A voice pack installed later by the
Manager may reuse the space: run `add` again then."""
import argparse, os, struct, sys, tempfile, time
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cpkinstall, mkvoice

AREA0, AREA1, INDEX, HDR, DATA0, SEC = 0x200000, 0x271000, 0x200000, 0x200700, 0x200800, 4096
X_FIRST, X_LAST = 0x9D, 0x9F
CLIP_END = 0x300000                                              # clips may lie past AREA1 (0x9A / 0x9B)
NAMES = {0x9D: "Satellite pass", 0x9E: "(reserved)", 0x9F: "(reserved)"}


def read_area(r):
    return bytearray(r.spi_read(AREA0, AREA1 - AREA0))


def entries(area):
    out = []
    for i in range((HDR - INDEX) // 8):
        ln, off = struct.unpack_from("<II", area, i * 8)
        a = 0x180000 + off
        if 0 < ln <= 0x40000 and DATA0 <= a and a + ln <= CLIP_END: out.append((0x10 + i, ln, a))
    return out


def gaps(area, ents):
    used = bytearray(AREA1 - DATA0)
    for _, ln, a in ents:
        e = min(a + ln, AREA1)
        if a < AREA1: used[a - DATA0:e - DATA0] = b"\1" * (e - a)
    res, start = [], None
    for k in range(AREA1 - DATA0):
        free = not used[k] and area[DATA0 - AREA0 + k] == 0xFF
        if free and start is None: start = k
        if not free and start is not None: res.append((DATA0 + start, k - start)); start = None
    if start is not None: res.append((DATA0 + start, AREA1 - DATA0 - start))
    return sorted(res, key=lambda g: -g[1])


def report(area):
    ents = entries(area)
    used = sum(ln for _, ln, _ in ents)
    g = gaps(area, ents)
    print("voice clips: %d, %.1f KB (%.1f s)" % (len(ents), used / 1024, used * 2 / 7937))
    print("free (blank, not used): %.1f KB in %d gaps; largest %.1f KB at %#x (%.1f s of speech)" % (
        sum(n for _, n in g) / 1024, len(g), (g[0][1] if g else 0) / 1024, g[0][0] if g else 0, (g[0][1] if g else 0) * 2 / 7937))
    for i in range(X_FIRST, X_LAST + 1):
        e = [x for x in ents if x[0] == i]
        print("  %#x %-16s %s" % (i, NAMES[i], "%d B at %#x" % (e[0][1], e[0][2]) if e else "-"))
    return ents, g


def write_patch(r, area, patches):
    """patches: [(address, bytes)]: whole sectors read-modify-written in one A5 session"""
    secs = sorted({(a + k) // SEC * SEC for a, b in patches for k in range(0, len(b), 1)})
    new = bytearray(area)
    for a, b in patches: new[a - AREA0:a - AREA0 + len(b)] = b
    r.cmd(0x50); time.sleep(0.2)                                 # the cable at 115200 for the data session
    if not r.cmd(0x56): print("warning: the Dock did not unlock the voice area (0x56)")
    r.a5_enter()
    try:
        for s in secs: r.a5_write(s, bytes(new[s - AREA0:s - AREA0 + SEC]), SEC)
    finally:
        r.a5_leave()
    return new


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("port"); ap.add_argument("cmd", choices=["report", "add", "remove"])
    ap.add_argument("--id", default="0x9D"); ap.add_argument("--text", default="Satellite pass.")
    ap.add_argument("--voice", default="Zira"); ap.add_argument("--rate", type=int, default=0)
    a = ap.parse_args()
    r = cpkinstall.Radio(a.port)
    area = read_area(r)
    ents, g = report(area)
    if a.cmd == "report": return
    vid = int(a.id, 0)
    if not X_FIRST <= vid <= X_LAST: sys.exit("id 0x9D..0x9F only")
    if a.cmd == "add" and any(e[0] == vid for e in ents): sys.exit("%#x is in use: remove it first" % vid)
    bk = "voxbackup_%s.bin" % time.strftime("%Y%m%d_%H%M%S")
    open(bk, "wb").write(area); print("backup:", bk)
    idx_at = INDEX + 8 * (vid - 0x10)
    if a.cmd == "remove":
        write_patch(r, area, [(idx_at, b"\xff" * 8)]); print("removed %#x" % vid); return
    with tempfile.TemporaryDirectory() as d:
        wav = mkvoice.tts_sapi([a.text], a.voice, a.rate, d)[0]
        x, rate = mkvoice.load_audio(wav)
        clip = bytes(mkvoice.adpcm_encode(mkvoice.to_clip(x, rate)))
    print("clip: %d B (%.2f s) '%s'" % (len(clip), len(clip) * 2 / 7937, a.text))
    fit = [(ad, n) for ad, n in g if n >= len(clip) + 16]
    if not fit: sys.exit("no free gap of %d bytes in the voice area: shorter text, or a smaller voice pack" % len(clip))
    ad = min(fit, key=lambda t: t[1])[0]                         # the smallest gap that fits
    ad = (ad + 3) & ~3
    write_patch(r, area, [(ad, clip), (idx_at, struct.pack("<II", len(clip), ad - 0x180000))])
    print("written %#x: %d B at %#x - the radio restarts" % (vid, len(clip), ad))


if __name__ == "__main__":
    main()
