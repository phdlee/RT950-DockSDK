"""gen_swlist.py - a small shortwave list for the emulator: swlist.db (docs/DATA_FILES.md section 3, version 1). The stations are invented.
    python -I sdk/testgen/gen_swlist.py samples/swdb/testdata/swlist.db"""
import os, struct, sys

LANG = ["English", "Korean", "Spanish"]
ST = [(5995, 0, 2400, 0, "Test Radio One"), (7345, 900, 1200, 1, "Sample Seoul"), (9580, 800, 1600, 0, "Example World"), (9580, 1600, 2000, 2, "Ejemplo Uno"),
      (11825, 0, 600, 1, "Sample Busan"), (15720, 1000, 1400, 0, "Pacific Test")]


def crc16(b, c=0):                                             # CRC-16 / CCITT (XMODEM), poly 0x1021, start 0
    for x in b:
        c ^= x << 8
        for _ in range(8): c = (c << 1 ^ 0x1021) & 0xFFFF if c & 0x8000 else c << 1 & 0xFFFF
    return c


lang = b"".join(l.encode().ljust(12, bytes(1)) for l in LANG)
rec = b"".join(struct.pack("<HHHBBBB22s", k, a, b, l, 0, 100, 0, n.encode()) for k, a, b, l, n in sorted(ST))
head = (b"SWDB" + struct.pack("<HHHH", 1, len(ST), len(LANG), crc16(lang + rec)) + b"2026-12-18".ljust(12, bytes(1)) + b"gen_swlist.py".ljust(24, bytes(1))).ljust(64, b"\xff")
os.makedirs(os.path.dirname(os.path.abspath(sys.argv[1])), exist_ok=True)
open(sys.argv[1], "wb").write((head + lang).ljust(0x200, b"\xff") + rec)
print(sys.argv[1], len(ST), "stations")
