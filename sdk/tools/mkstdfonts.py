"""mkstdfonts.py - work31: the Dock's standard fonts, one image for the SPI flash (the Manager carries it and writes it at 0x038000).

The six fonts every apps_all package used to carry in its own assets (about 25 KB each package): Barlow Semi Condensed SemiBold
11 / 14 / 20 ("S11" "S14" "S20", proportional) and JetBrains Mono Bold 11 / 16 / 26 ("M11" "M16" "M26", tabular), ASCII plus the
signs the packages used. An app opens them with font->open_std(&f, CEC_FONT_S11 ...) (FONT module version 2).

Image: a 64 byte header { u32 "CFNP", u16 version 1, u16 header size 64, u32 data size, u32 CRC-32 of the data, name[16] } and the
data: a table of n entries { char name[4], u32 offset in the data, u32 length } (n = 6, the order of CEC_FONT_*), then the CFNT fonts.

    python -I sdk/tools/mkstdfonts.py            -> sdk/fonts/stdfonts.bin
"""
import os, struct, sys, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import mkfontpack  # noqa: E402

FONTS = os.path.join(os.path.dirname(HERE), "fonts")
SANS, MONO = os.path.join(FONTS, "BarlowSemiCondensed-SemiBold.ttf"), os.path.join(FONTS, "JetBrainsMono-Bold.ttf")
EXTRA_S = "°±²µ·ΔΩπ…√∞≈"
EXTRA_M = "°±²µ·ΓΔΩθλπ…←↑→↓√∞≈▲▼✓"
SPEC = [  # name, ttf, height, tabular, extra signs (CEC_FONT_* order)
    ("S11", SANS, 11, False, EXTRA_S), ("S14", SANS, 14, False, EXTRA_S), ("S20", SANS, 20, False, EXTRA_S),
    ("M11", MONO, 11, True, EXTRA_M), ("M16", MONO, 16, True, EXTRA_M), ("M26", MONO, 26, True, EXTRA_M),
]
NAME = "CEC Std Fonts 1"
SPAN = 0x8000                                   # SPI 0x038000 .. 0x03FFFF


def build():
    blobs = []
    for name, ttf, h, tab, extra in SPEC:
        blobs.append(mkfontpack.build_spec({"ttf": ttf, "height": h, "range": ["0x20-0x7E"], "chars": extra, "tabular": tab}))
    table, off = b"", 12 * len(SPEC)
    for (name, *_), b in zip(SPEC, blobs):
        table += name.encode().ljust(4, b"\0") + struct.pack("<II", off, len(b))
        off += (len(b) + 3) & ~3
    data = table
    for b in blobs: data += b + b"\0" * (((len(b) + 3) & ~3) - len(b))
    head = struct.pack("<IHHII", 0x504E4643, 1, 64, len(data), zlib.crc32(data) & 0xFFFFFFFF) + NAME.encode().ljust(16, b"\0")
    img = head.ljust(64, b"\0") + data
    assert len(img) <= SPAN, "the fonts do not fit (%d > %d)" % (len(img), SPAN)
    return img


if __name__ == "__main__":
    img = build()
    out = os.path.join(FONTS, "stdfonts.bin")
    open(out, "wb").write(img)
    print(out, len(img), "bytes")
