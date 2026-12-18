"""mksignals.py - test signals for the hfdec service (samples/hfdecsvc): CW, RTTY, WEFAX, a WWV-like time station.
12 kHz mono 16 bit WAVs in ../testdata (the emulator resamples). python -I tools/mksignals.py"""
import math, os, random, struct, sys, wave

SR = 12000
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "testdata")
random.seed(5)


def save(name, x, noise=0.02):
    os.makedirs(OUT, exist_ok=True)
    with wave.open(os.path.join(OUT, name), "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int((v + random.gauss(0, noise)) * 20000)))) for v in x))
    print(name, len(x) / SR, "s")


# ---------------- CW ----------------
MORSE = {'A': '.-', 'B': '-...', 'C': '-.-.', 'D': '-..', 'E': '.', 'F': '..-.', 'G': '--.', 'H': '....', 'I': '..', 'J': '.---',
         'K': '-.-', 'L': '.-..', 'M': '--', 'N': '-.', 'O': '---', 'P': '.--.', 'Q': '--.-', 'R': '.-.', 'S': '...', 'T': '-',
         'U': '..-', 'V': '...-', 'W': '.--', 'X': '-..-', 'Y': '-.--', 'Z': '--..', '0': '-----', '1': '.----', '2': '..---',
         '3': '...--', '4': '....-', '5': '.....', '6': '-....', '7': '--...', '8': '---..', '9': '----.', '/': '-..-.', '?': '..--..'}


def cw(text, wpm, hz, amp=0.5):
    dit = 1.2 / wpm
    keys = []
    for word in text.split(' '):
        for ch in word:
            for e in MORSE[ch]:
                keys.append((1, dit if e == '.' else 3 * dit)); keys.append((0, dit))
            keys[-1] = (0, 3 * dit)
        keys[-1] = (0, 7 * dit)
    x, ph, env = [], 0.0, 0.0
    for on, d in keys:
        for _ in range(int(d * SR)):
            env += ((1.0 if on else 0.0) - env) * 0.02          # ~5 ms edges (no key clicks)
            ph += 2 * math.pi * hz / SR
            x.append(amp * env * math.sin(ph))
    return x


def make_cw():
    x = [0.0] * SR + cw("CQ CQ DE HL1ABC HL1ABC K", 20, 720) + cw("TEST 599 5NN BK", 28, 720) + [0.0] * SR
    save("cw.wav", x, 0.03)


# ---------------- RTTY ----------------
LTRS = "\x00E\nA SIU\rDRJNFCKTZLWHYPQOBG\x01MXV\x02"
FIGS = "\x003\n- '87\r$4\x07,!:(5+)2#6019?&\x01./=\x02"


def baudot(text):
    out, figs = [31, 31], False
    for ch in text:
        if ch in LTRS and ch not in "\x00\x01\x02":
            if figs and ch != ' ': out.append(31); figs = False
            out.append(LTRS.index(ch))
        elif ch in FIGS:
            if not figs: out.append(27); figs = True
            out.append(FIGS.index(ch))
    return out


def make_rtty():
    baud, shift, centre = 45.45, 170.0, 1500.0
    mark, space = centre - shift / 2, centre + shift / 2
    bits = [1] * int(baud * 1.0)                           # 1 s idle mark
    for c in baudot("RYRYRY CQ CQ DE HL1ABC HL1ABC 73 TEST 1234 THE QUICK BROWN FOX\n"):
        bits += [0] + [(c >> i) & 1 for i in range(5)] + [1, 1]   # start, 5 data LSB first, 1.5 stop (2 here)
    bits += [1] * int(baud)
    x, ph, t = [], 0.0, 0.0
    spb = SR / baud
    for i in range(int(len(bits) * spb)):
        b = bits[int(i / spb)]
        ph += 2 * math.pi * (mark if b else space) / SR
        x.append(0.5 * math.sin(ph))
    save("rtty.wav", [0.0] * (SR // 2) + x, 0.03)


# ---------------- WEFAX ----------------
def make_wefax():
    lpm, w = 120, 800
    line_s = 60.0 / lpm
    x, ph = [], 0.0

    def tone_of(g):                                        # 0 black 1500 Hz .. 1 white 2300 Hz
        return 1500.0 + 800.0 * g

    def emit(gfun, seconds):
        nonlocal ph
        n = int(seconds * SR)
        for i in range(n):
            t = i / SR
            ph += 2 * math.pi * tone_of(gfun(t)) / SR
            x.append(0.5 * math.sin(ph))

    emit(lambda t: 1.0 if int(t * 600) % 2 == 0 else 0.0, 4.0)   # start: 300 Hz black / white
    emit(lambda t: 1.0 if (t % line_s) / line_s < 0.05 else 0.0, 8.0)   # phasing: 5 % white at the line start
    def picture(t):                                          # bars, a frame and a diagonal
        row = int(t / line_s); u = (t % line_s) / line_s
        if u < 0.04 or u > 0.96: return 1.0
        if abs(u - (row % 40) / 40.0) < 0.01: return 0.0
        return 0.15 + 0.7 * (int(u * 8) % 2)
    emit(picture, 30 * line_s)
    emit(lambda t: 1.0 if int(t * 900) % 2 == 0 else 0.0, 4.0)   # stop: 450 Hz
    save("wefax.wav", [0.0] * SR + x, 0.02)


# ---------------- time station (WWV-like) ----------------
def wwv_code(hh, mm, doy):
    s = [0] * 60
    for p in (9, 19, 29, 39, 49, 59): s[p] = 2
    def put(val, pos, wts):
        for p, wv in zip(pos, wts):
            if val >= wv: s[p] = 1; val -= wv
    put(mm % 10, (13, 12, 11, 10), (8, 4, 2, 1)); put(mm // 10 * 10, (17, 16, 15), (40, 20, 10))
    put(hh % 10, (23, 22, 21, 20), (8, 4, 2, 1)); put(hh // 10 * 10, (26, 25), (20, 10))
    put(doy % 10, (33, 32, 31, 30), (8, 4, 2, 1)); put(doy % 100 // 10 * 10, (38, 37, 36, 35), (80, 40, 20, 10))
    put(doy // 100 * 100, (41, 40), (200, 100))
    s[0] = 3
    return s


def make_time():
    x = []
    start_ss, hh, mm = 52, 12, 33                          # the file starts at 12:33:52 UTC
    total = 8 + 60 + 60 + 10
    for k in range(total):
        sec = (start_ss + k) % 60
        mins = mm + (start_ss + k) // 60
        code = wwv_code(hh, mins % 60, 100)
        sym = code[sec]
        for i in range(SR):
            t = i / SR
            v = 0.0
            if sec == 0 and t < 0.8: v += 0.5 * math.sin(2 * math.pi * 1000 * t)      # the minute mark
            elif sec not in (29, 59) and t < 0.005: v += 0.5 * math.sin(2 * math.pi * 1000 * t)   # the tick
            dur = {0: 0.17, 1: 0.47, 2: 0.77}.get(sym, 0)
            if 0.03 <= t < 0.03 + dur: v += 0.15 * math.sin(2 * math.pi * 100 * t)
            else: v += 0.03 * math.sin(2 * math.pi * 100 * t)                      # the code's low level
            x.append(v)
    save("time.wav", x, 0.03)


if __name__ == "__main__":
    which = sys.argv[1:] or ["cw", "rtty", "wefax", "time"]
    for k in which: globals()["make_" + k]()
