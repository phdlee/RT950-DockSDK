"""
gen_sstv.py - make a test SSTV signal (WAV, 16-bit mono) from the public mode timings. Independent of the firmware's
encoder, so the module's decoder is tested against a second implementation.

    python -I gen_sstv.py robot36 test_robot36.wav [--rate 9600] [--png pattern.png] [--noise 0.05] [--clock 1.0]

The picture is the test pattern the sample checks: 8 colour bars (white yellow cyan green magenta red blue black) in
the upper half, a grey ramp below.
"""
import argparse, struct, wave
import numpy as np

MODES = {   # name: vis, lines, pre_us, robot, segments (kind, value, us); kinds: T tone Hz, S scan channel, P Robot separator
    "robot36":  (8, 240, 0, True, [("T", 1200, 9000), ("T", 1500, 3000), ("S", "Y", 88000), ("P", 0, 4500), ("T", 1900, 1500), ("S", "C", 44000)]),
    "martin1":  (44, 256, 0, False, [("T", 1200, 4862), ("T", 1500, 572), ("S", "G", 146432), ("T", 1500, 572), ("S", "B", 146432),
                                     ("T", 1500, 572), ("S", "R", 146432), ("T", 1500, 572)]),
    "martin2":  (40, 256, 0, False, [("T", 1200, 4862), ("T", 1500, 572), ("S", "G", 73216), ("T", 1500, 572), ("S", "B", 73216),
                                     ("T", 1500, 572), ("S", "R", 73216), ("T", 1500, 572)]),
    "scottie1": (60, 256, 9000, False, [("T", 1500, 1500), ("S", "G", 138240), ("T", 1500, 1500), ("S", "B", 138240), ("T", 1200, 9000),
                                        ("T", 1500, 1500), ("S", "R", 138240)]),
    "scottie2": (56, 256, 9000, False, [("T", 1500, 1500), ("S", "G", 88064), ("T", 1500, 1500), ("S", "B", 88064), ("T", 1200, 9000),
                                        ("T", 1500, 1500), ("S", "R", 88064)]),
}
BARS = [(255, 255, 255), (255, 255, 0), (0, 255, 255), (0, 255, 0), (255, 0, 255), (255, 0, 0), (0, 0, 255), (0, 0, 0)]


def pattern(lines):
    img = np.zeros((lines, 320, 3), np.float64)
    for i, c in enumerate(BARS): img[: lines // 2, i * 40:(i + 1) * 40] = c
    ramp = np.linspace(0, 255, 320)
    img[lines // 2:, :, :] = ramp[None, :, None]
    return img


def ycc(rgb):
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    y = 16 + (65.738 * r + 129.057 * g + 25.064 * b) / 256
    cr = 128 + (112.439 * r - 94.154 * g - 18.285 * b) / 256
    cb = 128 + (-37.945 * r - 74.494 * g + 112.439 * b) / 256
    return y, cr, cb


def schedule(mode, img):
    """piecewise-constant tone list [(duration_s, hz)]"""
    vis, lines, pre, robot, segs = MODES[mode]
    out = [(0.3, 1900), (0.01, 1200), (0.3, 1900), (0.03, 1200)]
    par = 0
    for i in range(7):
        b = (vis >> i) & 1; par ^= b; out.append((0.03, 1100 if b else 1300))
    out += [(0.03, 1100 if par else 1300), (0.03, 1200)]
    if pre: out.append((pre / 1e6, 1200))
    y_, cr_, cb_ = ycc(img)
    lv = lambda v: 1500 + np.clip(v, 0, 255) * 800 / 255
    for ln in range(lines):
        for kind, v, us in segs:
            d = us / 1e6
            if kind == "T": out.append((d, v))
            elif kind == "P": out.append((d, 2300 if ln & 1 else 1500))
            else:
                if v == "Y": row = y_[ln]
                elif v == "C": row = (cb_[ln] if ln & 1 else cr_[ln])[::2]
                else: row = img[ln, :, "RGB".index(v)]
                for p in row: out.append((d / len(row), lv(p)))
    return out


def synth(sched, rate, clock=1.0):
    ends = np.cumsum([d for d, _ in sched]) * clock
    hz = np.array([f for _, f in sched], np.float64)
    n = int(ends[-1] * rate) + int(0.5 * rate)
    t = (np.arange(n) + 0.5) / rate
    idx = np.minimum(np.searchsorted(ends, t, side="right"), len(hz) - 1)
    f = np.where(t < ends[-1], hz[idx], 1500.0)
    return np.sin(np.cumsum(2 * np.pi * f / rate))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("mode", choices=sorted(MODES)); ap.add_argument("out")
    ap.add_argument("--rate", type=int, default=9600); ap.add_argument("--noise", type=float, default=0.0)
    ap.add_argument("--clock", type=float, default=1.0, help="time scale (sound-card clock error), e.g. 1.0005")
    ap.add_argument("--lead", type=float, default=0.5, help="seconds of silence before the VIS")
    ap.add_argument("--png")
    a = ap.parse_args()
    img = pattern(MODES[a.mode][1])
    x = synth(schedule(a.mode, img), a.rate, a.clock)
    x = np.concatenate([np.zeros(int(a.lead * a.rate)), x])
    if a.noise: x = x + np.random.default_rng(1).normal(0, a.noise, len(x))
    pcm = np.clip(x * 0.6 * 32767, -32767, 32767).astype("<i2")
    with wave.open(a.out, "wb") as w:
        w.setnchannels(1); w.setsampwidth(2); w.setframerate(a.rate); w.writeframes(pcm.tobytes())
    if a.png:
        from PIL import Image
        Image.fromarray(img.astype(np.uint8)).save(a.png)
    print(f"{a.out}: {a.mode}, {len(x) / a.rate:.1f} s at {a.rate} Hz")


if __name__ == "__main__":
    main()
