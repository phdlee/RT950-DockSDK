"""
mkfontpack.py - make and inspect CFNT fonts (anti-aliased, proportional, UTF-8, sparse code point ranges) for api->font_*.

    python -I mkfontpack.py out.cfnt  FONT.ttf  HEIGHT_PX  [options]        make a font
    python -I mkfontpack.py --info out.cfnt                                  print what a font holds
    python -I mkfontpack.py --preview out.png out.cfnt "text to draw" [--fg #FFFFFF --bg #000000 --scale 3]

Options for making:
  --range 0x20-0x7E        code points to include (repeatable; default: ASCII 0x20-0x7E when nothing else is given)
  --chars "0123456789.:"   these characters (repeatable)
  --text FILE.txt          every character of a UTF-8 text file (e.g. all the strings of an app: only what the app shows is stored)
  --sx 0.85                horizontal squeeze (condensed look)
  --bold N                 thicken the strokes by N / 8 pixel (synthetic bold)
  --tabular                the digits all get the advance of the widest digit
  --gamma 1.0              coverage curve (> 1 lighter, < 1 heavier edges)
  --letter-spacing N       extra pixels after every glyph (can be negative)
  --index N                face index inside a .ttc file

HEIGHT_PX is the cell height: ascent + descent of the font scaled to fit. The radio side: sdk/include/cec/font.h.
The renderer in this file (render / to_rgb565) does exactly what the radio does, so tests can compare screenshots pixel by pixel.
Use free fonts only (SIL OFL, Apache, DejaVu licence ...) in anything you distribute; only the bitmaps derived from the font are stored.
"""
import struct, sys, argparse

MAGIC = b"CFN1"
HDR = 16
SS = 4


# ------------------------------------------------------------------ reading ------------------------------------------------------------------
class Font:
    def __init__(self, blob):
        if blob[:4] != MAGIC or blob[7] not in (1, 2): raise ValueError("not a CFNT font")
        self.blob = bytes(blob)
        self.height, self.ascent, self.gap = blob[4], blob[5], blob[6]
        self.fmt = blob[7]       # 1: 5/6 bit blend, 2: exact 8 bit blend with 15 levels (Ferrite)
        self.nranges, self.nglyphs = struct.unpack_from("<HH", blob, 8)
        self.ranges = [struct.unpack_from("<IHH", blob, HDR + 8 * i) for i in range(self.nranges)]
        g0 = HDR + 8 * self.nranges
        self.glyph_table = g0
        self.glyphs = []
        for i in range(self.nglyphs):
            b = blob[g0 + 8 * i: g0 + 8 * i + 8]
            self.glyphs.append((b[0] | b[1] << 8 | b[2] << 16, b[3], b[4], b[5], struct.unpack("b", b[6:7])[0], struct.unpack("b", b[7:8])[0]))  # off w h adv xoff top

    def glyph(self, cp):
        for first, count, base in self.ranges:
            if first <= cp < first + count:
                i = base + cp - first
                return self.glyphs[i] if i < self.nglyphs else None
        return None

    def codepoints(self):
        for first, count, base in self.ranges:
            for k in range(count): yield first + k

    def row(self, g, r):
        off, w, h = g[0], g[1], g[2]
        rb = (w + 1) // 2
        d = self.blob[off + r * rb: off + (r + 1) * rb]
        return [((d[x >> 1] & 15) if x & 1 else d[x >> 1] >> 4) for x in range(w)]

    def width(self, text):
        t = 0
        for ch in text:
            g = self.glyph(ord(ch))
            t += g[3] if g else self.height // 3
        return t


def mix565(b, f, a):
    br, bg, bb = (b >> 11) & 31, (b >> 5) & 63, b & 31
    fr, fg, fb = (f >> 11) & 31, (f >> 5) & 63, f & 31
    return (((br * (16 - a) + fr * a) // 16) << 11) | (((bg * (16 - a) + fg * a) // 16) << 5) | ((bb * (16 - a) + fb * a) // 16)


def mix_exact(b, f, a):
    """format 2: Ferrite gfx.rs blend (8 bit channels, a 0..15, floor division)"""
    ex5 = lambda v: v * 255 // 31
    ex6 = lambda v: v * 255 // 63
    m = lambda x, y: x + ((y - x) * a) // 15
    r = m(ex5((b >> 11) & 31), ex5((f >> 11) & 31)); g = m(ex6((b >> 5) & 63), ex6((f >> 5) & 63)); bl = m(ex5(b & 31), ex5(f & 31))
    return ((r >> 3) << 11) | ((g >> 2) << 5) | (bl >> 3)


def rgb565(c):
    c = c.lstrip("#")
    r, g, b = int(c[0:2], 16), int(c[2:4], 16), int(c[4:6], 16)
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def render(font, text, fg, bg, max_w=240):
    """Draw text the way the radio does: returns (rows of RGB565 values, width). The cells are font.height tall and advance wide."""
    cells = []
    x = 0
    for ch in text:
        g = font.glyph(ord(ch))
        adv = g[3] if g else font.height // 3
        if x + adv > max_w: break
        cells.append((g, adv)); x += adv
    rows = [[bg] * x for _ in range(font.height)]
    x = 0
    for g, adv in cells:
        if g:
            off, w, h, _, xoff, top = g
            first = font.ascent - top
            for r in range(font.height):
                gr = r - first
                if 0 <= gr < h and w > 0:
                    cov = font.row(g, gr)
                    for k in range(adv):
                        gx = k - xoff
                        if 0 <= gx < min(w, 127):
                            v = cov[gx]
                            if v: rows[r][x + k] = mix_exact(bg, fg, v) if font.fmt == 2 else mix565(bg, fg, v + (v >> 3))
        x += adv
    return rows, x


def to_rgb(v):
    r, g, b = (v >> 11) & 31, (v >> 5) & 63, v & 31
    return (r << 3 | r >> 2, g << 2 | g >> 4, b << 3 | b >> 2)


# ------------------------------------------------------------------ making ------------------------------------------------------------------
def build(ttf, height, cps, sx=1.0, bold=0, tabular=False, gamma=1.0, spacing=0, index=0):
    from PIL import Image, ImageDraw, ImageFont
    size = float(height)
    for _ in range(60):
        f = ImageFont.truetype(ttf, int(round(size * SS)), index=index)
        a, d = f.getmetrics()
        if (a + d) / SS <= height: break
        size -= 0.5
    asc, desc = f.getmetrics()
    asc += (-asc) % SS                                       # baseline on a whole pixel of the reduced image
    ascent = min(asc // SS, height)
    glyphs = {}
    pad = SS * 3
    for cp in sorted(cps):
        ch = chr(cp)
        try:
            adv_f = f.getlength(ch) / SS * sx
        except Exception:
            continue
        W = int(f.getlength(ch) + pad * 2 + SS * 4); H = asc + desc + pad * 2
        W += (-W) % SS; H += (-H) % SS
        im = Image.new("L", (W, H), 0)
        dr = ImageDraw.Draw(im)
        dr.text((pad, pad + asc), ch, font=f, fill=255, anchor="ls", stroke_width=int(round(bold * SS / 8)), stroke_fill=255)
        small = im.resize((W // SS, H // SS), Image.BOX)
        if sx != 1.0:
            small = small.resize((max(1, int(round(small.width * sx))), small.height), Image.LANCZOS)
        bb = small.getbbox()
        base_row = (pad + asc) // SS
        if bb is None:
            glyphs[cp] = dict(w=0, h=0, adv=max(1, int(round(adv_f)) + spacing), xoff=0, top=0, data=b"")
            continue
        x0, y0, x1, y1 = bb
        crop = small.crop((x0, y0, x1, y1))
        w, h = crop.size
        px = crop.load()
        rows = bytearray()
        for yy in range(h):
            vals = []
            for xx in range(w):
                v = px[xx, yy] / 255.0
                if gamma != 1.0: v = v ** gamma
                vals.append(max(0, min(15, int(round(v * 15)))))
            if w & 1: vals.append(0)
            for i in range(0, len(vals), 2): rows.append(vals[i] << 4 | vals[i + 1])
        xoff = int(round(x0 - pad * sx / SS))
        top = base_row - y0
        glyphs[cp] = dict(w=w, h=h, adv=max(1, int(round(adv_f)) + spacing), xoff=xoff, top=top, data=bytes(rows))
    if tabular:
        digs = [c for c in range(0x30, 0x3A) if c in glyphs]
        if digs:
            wmax = max(glyphs[c]["adv"] for c in digs)
            for c in digs:
                g = glyphs[c]; g["xoff"] += (wmax - g["adv"]) // 2; g["adv"] = wmax
    return pack(glyphs, height, ascent, 0)


def pack(glyphs, height, ascent, gap):
    cps = sorted(glyphs)
    ranges = []                                       # (first, count, base)
    for i, cp in enumerate(cps):
        if ranges and ranges[-1][0] + ranges[-1][1] == cp: ranges[-1][1] += 1
        else: ranges.append([cp, 1, i])
    if len(ranges) >= 512 or len(cps) >= 65535: raise ValueError("too many ranges / glyphs")
    head = MAGIC + bytes([height, ascent, gap, 1]) + struct.pack("<HHI", len(ranges), len(cps), 0)
    table_len = HDR + 8 * len(ranges) + 8 * len(cps)
    rng = b"".join(struct.pack("<IHH", a, b, c) for a, b, c in ranges)
    data = bytearray(); recs = bytearray()
    for cp in cps:
        g = glyphs[cp]
        off = table_len + len(data)
        if off >= 1 << 24: raise ValueError("font larger than 16 MB")
        if g["w"] > 127: raise ValueError("glyph U+%04X is %d pixels wide (limit 127): use a smaller height" % (cp, g["w"]))
        recs += struct.pack("<I", off)[:3] + bytes([g["w"], g["h"], min(255, g["adv"])]) + struct.pack("bb", max(-128, min(127, g["xoff"])), max(-128, min(127, g["top"])))
        data += g["data"]
    return head + rng + bytes(recs) + bytes(data)


def resolve_ttf(spec, base="."):
    """a path (relative to base), or an alias of a free font that ships with matplotlib: dejavu:Sans, dejavu:SansBold, dejavu:Mono, dejavu:MonoBold, dejavu:SerifBold ..."""
    import os
    if spec.lower().startswith("dejavu:"):
        import matplotlib
        name = {"Sans": "DejaVuSans", "SansBold": "DejaVuSans-Bold", "Mono": "DejaVuSansMono", "MonoBold": "DejaVuSansMono-Bold",
                "Serif": "DejaVuSerif", "SerifBold": "DejaVuSerif-Bold", "SansCond": "DejaVuSansCondensed"}[spec.split(":", 1)[1]]
        return os.path.join(os.path.dirname(matplotlib.__file__), "mpl-data", "fonts", "ttf", name + ".ttf")
    return spec if os.path.isabs(spec) else os.path.join(base, spec)


def build_spec(it, base="."):
    """the same options as the command line, from a dict (mkassets.py "font" assets): ttf, height, range[], chars, text, sx, bold, tabular, gamma, spacing"""
    import os
    cps = set()
    for r in it.get("range", []):
        a, _, b = r.partition("-"); cps.update(range(int(a, 0), int(b, 0) + 1 if b else int(a, 0) + 1))
    cps.update(ord(c) for c in it.get("chars", ""))
    if it.get("text"): cps.update(ord(c) for c in open(os.path.join(base, it["text"]), encoding="utf-8").read() if c not in chr(13) + chr(10) + chr(9))
    if not cps: cps.update(range(0x20, 0x7F))
    return build(resolve_ttf(it["ttf"], base), int(it["height"]), cps, it.get("sx", 1.0), it.get("bold", 0), it.get("tabular", False), it.get("gamma", 1.0), it.get("spacing", 0), it.get("index", 0))


def parse_cps(args):
    cps = set()
    for r in args.range or []:
        a, _, b = r.partition("-")
        lo = int(a, 0); hi = int(b, 0) if b else lo
        cps.update(range(lo, hi + 1))
    for c in args.chars or []: cps.update(ord(ch) for ch in c)
    if args.text:
        cps.update(ord(ch) for ch in open(args.text, encoding="utf-8").read() if ch not in "\r\n\t")
    if not cps: cps.update(range(0x20, 0x7F))
    return cps


def info(blob):
    f = Font(blob)
    print("CFNT: height %d, ascent %d, %d ranges, %d glyphs, %d bytes (%.1f KB)" % (f.height, f.ascent, f.nranges, f.nglyphs, len(blob), len(blob) / 1024))
    for first, count, base in f.ranges:
        print("   U+%04X..U+%04X  %d glyphs" % (first, first + count - 1, count))
    wmax = max((g[1] for g in f.glyphs), default=0)
    print("   widest glyph %d px, widest advance %d px" % (wmax, max((g[3] for g in f.glyphs), default=0)))


def main():
    ap = argparse.ArgumentParser(add_help=False)
    ap.add_argument("--info"); ap.add_argument("--preview"); ap.add_argument("--fg", default="#FFFFFF"); ap.add_argument("--bg", default="#000000")
    ap.add_argument("--scale", type=int, default=3)
    ap.add_argument("--range", action="append"); ap.add_argument("--chars", action="append"); ap.add_argument("--text")
    ap.add_argument("--sx", type=float, default=1.0); ap.add_argument("--bold", type=int, default=0); ap.add_argument("--tabular", action="store_true")
    ap.add_argument("--gamma", type=float, default=1.0); ap.add_argument("--letter-spacing", type=int, default=0); ap.add_argument("--index", type=int, default=0)
    ap.add_argument("pos", nargs="*")
    args = ap.parse_args()
    if args.info:
        info(open(args.info, "rb").read()); return
    if args.preview:
        font = Font(open(args.pos[0], "rb").read()); text = args.pos[1]
        from PIL import Image
        rows, w = render(font, text, rgb565(args.fg), rgb565(args.bg), 10 ** 6)
        im = Image.new("RGB", (max(1, w), font.height))
        im.putdata([to_rgb(v) for row in rows for v in row])
        im = im.resize((max(1, w) * args.scale, font.height * args.scale), Image.NEAREST); im.save(args.preview)
        print("preview", args.preview, w, "x", font.height); return
    if len(args.pos) != 3: print(__doc__); sys.exit(1)
    out, ttf, height = args.pos[0], args.pos[1], int(args.pos[2])
    blob = build(resolve_ttf(ttf), height, parse_cps(args), args.sx, args.bold, args.tabular, args.gamma, args.letter_spacing, args.index)
    open(out, "wb").write(blob)
    info(blob)


if __name__ == "__main__":
    main()
