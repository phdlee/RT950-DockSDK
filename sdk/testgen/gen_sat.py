"""gen_testdata.py - satellite test data for the emulator: sats.tle (TLE sets with an epoch of 2026-11-30, plausible elements, valid
checksums - not real positions) and satinfo.db (the Dock's satinfo format: header "SATI" v1, 56 byte records sorted by NORAD).
    python -I sdk/testgen/gen_sat.py testdata [seconds]   (TEST-SAT overhead that many seconds from now, default 60; work7
    test_sleepev.json: 1200, so the reserved pass is still ahead when the radio sleeps)"""
import math, os, struct, sys, time

out = sys.argv[1] if len(sys.argv) > 1 else "testdata"
os.makedirs(out, exist_ok=True)
EPOCH = "26334.50000000"                      # 2026-11-30 12:00 UTC


def ck(line):
    s = 0
    for c in line[:68]:
        if c.isdigit(): s += int(c)
        elif c == "-": s += 1
    return line[:68] + str(s % 10)


def tle(name, norad, inc, raan, ecc, argp, ma, mm, epoch=None):
    l1 = "1 %05dU 98067A   %s  .00010000  00000-0  18000-3 0  999" % (norad, epoch or EPOCH)
    l1 = ck(l1.ljust(68))
    l2 = "2 %05d %8.4f %8.4f %07d %8.4f %8.4f %11.8f%5d" % (norad, inc, raan, int(ecc * 1e7), argp, ma, mm, 1000)
    l2 = ck(l2.ljust(68))
    return "%s\n%s\n%s\n" % (name, l1, l2)


SATS = [("ISS (ZARYA)", 25544, 51.64, 120.0, 0.0005, 80.0, 280.0, 15.50),
        ("SO-50", 27607, 64.55, 200.0, 0.0080, 100.0, 40.0, 14.80),
        ("AO-91", 43017, 97.60, 300.0, 0.0200, 200.0, 160.0, 14.83),
        ("RS-44", 44909, 82.52, 30.0, 0.0200, 10.0, 350.0, 12.80),
        ("FO-29", 24278, 98.55, 250.0, 0.0350, 90.0, 270.0, 13.53),
        ("CUBEBEL-2", 57166, 97.40, 60.0, 0.0010, 150.0, 210.0, 15.20)]

# TEST-SAT: over the emulator's GPS position (Seoul) one minute (argv[2] seconds) after this runs, so a test can reserve it and see the alert
LAT, LON, INC = 37.5665, 126.978, 97.6
t0 = time.time() + (int(sys.argv[2]) if len(sys.argv) > 2 else 60)
g = time.gmtime(t0)
day = g.tm_yday + (g.tm_hour * 3600 + g.tm_min * 60 + g.tm_sec) / 86400.0
ep = "%02d%012.8f" % (g.tm_year % 100, day)
jd = t0 / 86400.0 + 2440587.5; tu = (jd - 2451545.0) / 36525.0
gm = (-6.2e-6 * tu ** 3 + 0.093104 * tu ** 2 + (876600.0 * 3600.0 + 8640184.812866) * tu + 67310.54841) / 240.0 % 360.0
u = math.degrees(math.asin(math.sin(math.radians(LAT)) / math.sin(math.radians(INC))))
raan = (LON + gm - math.degrees(math.atan2(math.cos(math.radians(INC)) * math.sin(math.radians(u)), math.cos(math.radians(u))))) % 360.0
SATS.insert(0, ("TEST-SAT", 99001, INC, raan, 0.0010, 0.0, u, 14.80, ep))
open(os.path.join(out, "sats.tle"), "w", newline="\n").write("".join(tle(*s) for s in SATS))


def f10(mhz): return int(round(mhz * 100000))


# norad, up_lo, up_hi, down_lo, down_hi, mode, kind, invert, baud, desc     (kind: 0 TX only, 1 FM, 2 linear, |0x80 beacon)
CH = [(24278, 145.900, 146.000, 435.900, 435.800, "LSB", 2, 1, 0, "Mode V/U linear"),
      (24278, 0, 0, 435.795, 0, "CW", 0x80, 0, 0, "CW beacon"),
      (25544, 145.990, 0, 437.800, 0, "FM", 1, 0, 0, "Mode V/U FM rpt"),
      (25544, 145.825, 0, 145.825, 0, "AFSK", 0x81, 0, 1200, "APRS digi 1200"),
      (25544, 0, 0, 145.800, 0, "FM", 0, 0, 0, "SSTV / voice"),
      (25544, 0, 0, 145.810, 0, "CW", 0x80, 0, 0, "test CW beacon"),
      (25544, 0, 0, 145.820, 0, "BPSK", 0x80, 0, 9600, "test BPSK 9600"),
      (27607, 145.850, 0, 436.795, 0, "FM", 1, 0, 0, "Mode V/U FM rpt"),
      (43017, 435.250, 0, 145.960, 0, "FM", 1, 0, 0, "Mode U/V FM rpt"),
      (44909, 145.935, 145.995, 435.610, 435.670, "USB", 2, 1, 0, "Mode V/U linear"),
      (44909, 0, 0, 435.605, 0, "CW", 0x80, 0, 0, "CW beacon"),
      (57166, 0, 0, 436.635, 0, "BPSK", 0x80, 0, 9600, "telemetry beacon"),
      (99001, 145.850, 0, 435.300, 0, "FM", 0x81, 0, 1200, "test FM + beacon"),
      (99001, 0, 0, 435.310, 0, "CW", 0x80, 0, 0, "test CW beacon"),
      (99001, 0, 0, 435.320, 0, "BPSK", 0x80, 0, 9600, "test BPSK 9600")]
CH.sort(key=lambda c: c[0])
rec = b""
for no, ul, uh, dl, dh, mode, kind, inv, baud, desc in CH:
    rec += struct.pack("<IIIII8sBBH24s", no, f10(ul), f10(uh), f10(dl), f10(dh), mode.encode(), kind, inv, baud, desc.encode())
assert len(rec) == 56 * len(CH)
open(os.path.join(out, "satinfo.db"), "wb").write(b"SATI" + struct.pack("<HHII", 1, 56, len(CH), 0) + rec)
print("%s: %d satellites, %d channels" % (out, len(SATS), len(CH)))
