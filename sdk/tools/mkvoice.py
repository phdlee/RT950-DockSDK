"""
mkvoice.py - voice packs for the RT-950 Pro (Dock): the 60 spoken prompts of one language as a .cvp file the CEC RT-950
Manager installs into language 1 or 2 of the radio (docs/VOICE_PACK.md).

  python -I sdk/tools/mkvoice.py prompts                         list the 60 prompts (index, key, English, note)
  python -I sdk/tools/mkvoice.py template th                     write voice/th.json: the texts to translate (English filled in)
  python -I sdk/tools/mkvoice.py build voice/th.json -o th.cvp   speak the texts with a TTS engine and make the pack
          [--engine sapi|gtts] [--voice NAME] [--rate N] [--wavs DIR]
  python -I sdk/tools/mkvoice.py wavs DIR -o my.cvp --lang xx --name "My voice" [--native ...]   a pack from recordings (NN_key.wav)
  python -I sdk/tools/mkvoice.py info  pack.cvp                  what is in a pack
  python -I sdk/tools/mkvoice.py play  pack.cvp -o DIR           decode the pack back to WAV files (listen before you install)
  python -I sdk/tools/mkvoice.py extract spiflash.bin --lang 0|1 -o en.cvp   the factory voice of an SPI image as a pack

Language text file (voice/<code>.json): { "lang": "ko", "name": "Korean", "native": "...", "engine": "sapi",
  "voice": "Heami", "texts": { "zero": "...", "one": "...", ... } }  - every key of sdk/voice/prompts.json.
TTS engines: "sapi" = the Windows voices (offline; Settings > Time & language > Speech adds languages),
             "gtts" = Google Translate TTS (online, pip gTTS; text only is sent).
Audio: 7937 Hz, the radio's 4-bit ADPCM (drivers/voice/voice.c), each clip trimmed, normalised, at most 10 s.

.cvp file: "CVP1" u16 version 1, u16 count 60, name[16] (ASCII, the radio's Language menu), code[8], native[24] (UTF-8),
u32 rate 7937, u32 data bytes, u32 len[60], then the ADPCM clips one after another; u32 CRC-32 of everything before at the end.
"""
import json, os, struct, subprocess, sys, tempfile, wave, zlib

HERE = os.path.dirname(os.path.abspath(__file__))
PROMPTS = os.path.join(HERE, "..", "voice", "prompts.json")
RATE = 7937
MAX_CLIP = 0xA000                       # the firmware refuses longer clips (10.3 s)
N = 60

IDX = [-1, -1, -1, -1, 2, 4, 6, 8, -1, -1, -1, -1, 2, 4, 6, 8]
STEP = [7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130,
        143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282,
        1411, 1552, 1707, 1878]


def prompts():
    return json.load(open(PROMPTS, encoding="utf-8"))["prompts"]


# ---------------- the radio's ADPCM (12 bit, 59 steps; high nibble first) ----------------
def adpcm_decode(b):
    p = ix = 0
    out = []
    for byte in b:
        for code in (byte >> 4, byte & 15):
            st = STEP[ix]; ix = max(0, min(58, ix + IDX[code]))
            d = st >> 3
            if code & 4: d += st
            if code & 2: d += st >> 1
            if code & 1: d += st >> 2
            p = max(-0x800, p - d) if code & 8 else min(0x7FF, p + d)
            out.append(p)
    return out


def adpcm_encode(samples):
    """samples: ints -2048..2047 -> bytes (two codes per byte, high nibble first)"""
    p = ix = 0
    codes = []
    for x in samples:
        st = STEP[ix]
        diff = x - p
        code = 0
        if diff < 0: code = 8; diff = -diff
        if diff >= st: code |= 4; diff -= st
        if diff >= st >> 1: code |= 2; diff -= st >> 1
        if diff >= st >> 2: code |= 1
        # the decoder's step (same arithmetic, so encoder and radio never drift apart)
        d = st >> 3
        if code & 4: d += st
        if code & 2: d += st >> 1
        if code & 1: d += st >> 2
        p = max(-0x800, p - d) if code & 8 else min(0x7FF, p + d)
        ix = max(0, min(58, ix + IDX[code]))
        codes.append(code)
    if len(codes) & 1: codes.append(0)
    return bytes((codes[i] << 4) | codes[i + 1] for i in range(0, len(codes), 2))


# ---------------- audio helpers (numpy) ----------------
def load_audio(path):
    """any WAV / MP3 -> (float mono, rate)"""
    import numpy as np
    if path.lower().endswith(".wav"):
        try:
            w = wave.open(path)
            n, ch, sw, r = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
            raw = w.readframes(n)
            if sw == 2: x = np.frombuffer(raw, dtype=np.int16).astype(np.float32) / 32768
            elif sw == 1: x = (np.frombuffer(raw, dtype=np.uint8).astype(np.float32) - 128) / 128
            elif sw == 4: x = np.frombuffer(raw, dtype=np.int32).astype(np.float32) / 2147483648
            else: raise ValueError("sample width")
            if ch > 1: x = x.reshape(-1, ch).mean(axis=1)
            return x, r
        except wave.Error:
            pass
    import av
    with av.open(path) as c:
        frames = []
        r = None
        for f in c.decode(audio=0):
            a = f.to_ndarray().astype(np.float32)
            if a.ndim > 1: a = a.mean(axis=0) if a.shape[0] < a.shape[1] else a.mean(axis=1)
            if f.format.name.startswith("s16"): a = a / 32768
            frames.append(a.reshape(-1)); r = f.sample_rate
        return np.concatenate(frames), r


def to_clip(x, r, gain_db=0.0):
    """float audio -> radio samples (7937 Hz, -2048..2047): resample, high-pass, trim, normalise"""
    import numpy as np
    if len(x) == 0: return []
    # anti-alias: windowed-sinc low-pass at 3.6 kHz (keeps the consonants), then linear interpolation
    if r > RATE:
        fc = 3600.0 / r
        n = np.arange(-48, 49)
        h = 2 * fc * np.sinc(2 * fc * n) * np.blackman(len(n))
        x = np.convolve(x, h / h.sum(), mode="same")
    t = np.arange(0, len(x) / r, 1 / RATE)
    y = np.interp(t, np.arange(len(x)) / r, x)
    y = y - np.convolve(y, np.ones(64) / 64, mode="same")          # remove DC / rumble
    y = np.append(y[0], y[1:] - 0.5 * y[:-1])                       # light pre-emphasis: the small speaker loses the highs
    a = np.abs(y)
    env = np.convolve(a, np.ones(80) / 80, mode="same")
    thr = max(env.max() * 0.04, 1e-4)
    idx = np.where(env > thr)[0]
    if len(idx):
        s, e = max(0, idx[0] - 160), min(len(y), idx[-1] + 240)    # 20 ms before, 30 ms after
        y = y[s:e]
    pk = np.abs(y).max() or 1.0
    y = y / pk * 0.92 * (10 ** (gain_db / 20))
    fade = min(40, len(y) // 4)
    if fade: y[:fade] *= np.linspace(0, 1, fade); y[-fade:] *= np.linspace(1, 0, fade)
    return [int(max(-2048, min(2047, round(v * 2047)))) for v in y]


# ---------------- TTS ----------------
def tts_sapi(texts, voice, rate, outdir):
    """Windows voices through System.Speech (one PowerShell for all clips)"""
    jobs = os.path.join(outdir, "jobs.txt")
    with open(jobs, "w", encoding="utf-8") as f:
        for i, t in enumerate(texts): f.write(f"{i}\t{t}\n")
    ps = ("Add-Type -AssemblyName System.Speech; $s = New-Object System.Speech.Synthesis.SpeechSynthesizer; "
          "$v = $s.GetInstalledVoices() | Where-Object { $_.VoiceInfo.Name -like '*" + (voice or "") + "*' -or $_.VoiceInfo.Culture.Name -like '" + (voice or "") + "*' } | Select-Object -First 1; "
          "if ($v) { $s.SelectVoice($v.VoiceInfo.Name) } else { Write-Error 'no such voice'; exit 3 }; "
          f"$s.Rate = {int(rate)}; "
          "Get-Content -Encoding UTF8 '" + jobs + "' | ForEach-Object { $p = $_.Split([char]9, 2); "
          "$s.SetOutputToWaveFile((Join-Path '" + outdir + "' ($p[0] + '.wav'))); $s.Speak($p[1]) }; $s.SetOutputToNull()")
    r = subprocess.run(["powershell", "-NoProfile", "-Command", ps], capture_output=True, text=True)
    if r.returncode: raise SystemExit("SAPI failed: " + (r.stderr or r.stdout).strip() + "\n(installed voices: powershell \"Add-Type -AssemblyName System.Speech; (New-Object System.Speech.Synthesis.SpeechSynthesizer).GetInstalledVoices().VoiceInfo\")")
    return [os.path.join(outdir, f"{i}.wav") for i in range(len(texts))]


def tts_gtts(texts, lang, outdir):
    from gtts import gTTS
    out = []
    for i, t in enumerate(texts):
        p = os.path.join(outdir, f"{i}.mp3")
        gTTS(t, lang=lang).save(p)
        out.append(p)
        print(f"  gtts {i + 1}/{len(texts)} {t}", flush=True)
    return out


# ---------------- packs ----------------
def pack(name, code, native, clips):
    assert len(clips) == N
    for i, c in enumerate(clips):
        if len(c) > MAX_CLIP: raise SystemExit(f"prompt {i} ({prompts()[i]['key']}) is {len(c)} bytes, more than {MAX_CLIP}: make it shorter")
    na = name.encode("ascii", "replace")[:15]
    h = b"CVP1" + struct.pack("<HH", 1, N) + na.ljust(16, b"\0") + code.encode("ascii")[:7].ljust(8, b"\0")
    nb = native.encode("utf-8")[:23]
    h += nb.ljust(24, b"\0") + struct.pack("<II", RATE, sum(len(c) for c in clips)) + b"".join(struct.pack("<I", len(c)) for c in clips)
    body = h + b"".join(clips)
    return body + struct.pack("<I", zlib.crc32(body) & 0xFFFFFFFF)


def unpack(b):
    if b[:4] != b"CVP1": raise SystemExit("not a voice pack (.cvp)")
    if struct.unpack("<I", b[-4:])[0] != zlib.crc32(b[:-4]) & 0xFFFFFFFF: raise SystemExit("voice pack damaged (CRC)")
    ver, n = struct.unpack_from("<HH", b, 4)
    name = b[8:24].split(b"\0")[0].decode("ascii"); code = b[24:32].split(b"\0")[0].decode("ascii")
    native = b[32:56].split(b"\0")[0].decode("utf-8", "replace")
    rate, total = struct.unpack_from("<II", b, 56)
    lens = struct.unpack_from(f"<{n}I", b, 64)
    o = 64 + 4 * n; clips = []
    for L in lens: clips.append(b[o:o + L]); o += L
    return dict(name=name, code=code, native=native, rate=rate, clips=clips)


def clips_from_files(files, gain=0.0):
    out = []
    for f in files:
        x, r = load_audio(f)
        out.append(adpcm_encode(to_clip(x, r, gain)))
    return out


def report(p, path):
    tot = sum(len(c) for c in p["clips"])
    print(f"{path}: {p['name']} ({p['code']}, {p['native']}) {N} prompts, {tot} bytes = {tot * 2 / RATE:.1f} s of speech")


def main(a):
    if not a or a[0] in ("-h", "--help"): print(__doc__); return
    cmd = a[0]
    def opt(k, d=None):
        return a[a.index(k) + 1] if k in a else d
    P = prompts()
    if cmd == "prompts":
        for i, p in enumerate(P): print(f"{i:2} {p['key']:<11} {p['en']:<22} {p.get('note', '')}")
        return
    if cmd == "template":
        code = a[1]; d = os.path.join(os.getcwd(), "voice"); os.makedirs(d, exist_ok=True)
        f = opt("-o", os.path.join(d, code + ".json"))
        json.dump({"lang": code, "name": "", "native": "", "engine": "gtts", "voice": "", "rate": 0,
                   "texts": {p["key"]: p["en"] for p in P}, "notes": {p["key"]: p["note"] for p in P if "note" in p}},
                  open(f, "w", encoding="utf-8"), ensure_ascii=False, indent=1)
        print(f"{f}: translate every text (short, natural words), fill name (ASCII, shown in the radio's Language menu) and native")
        return
    if cmd == "build":
        L = json.load(open(a[1], encoding="utf-8"))
        texts = [L["texts"][p["key"]] for p in P]
        eng = opt("--engine", L.get("engine", "gtts")); voice = opt("--voice", L.get("voice", "")); rate = int(opt("--rate", L.get("rate", 0)))
        out = opt("-o", os.path.splitext(a[1])[0] + ".cvp")
        with tempfile.TemporaryDirectory() as td:
            if eng == "sapi": files = tts_sapi(texts, voice or L["lang"], rate, td)
            elif eng == "gtts": files = tts_gtts(texts, L.get("gtts_lang", L["lang"]), td)
            else: raise SystemExit("engine: sapi or gtts")
            clips = clips_from_files(files, float(L.get("gain_db", 0)))
        b = pack(L["name"], L["lang"], L.get("native", ""), clips)
        open(out, "wb").write(b); report(unpack(b), out)
        return
    if cmd == "wavs":
        d = a[1]; files = []
        for i, p in enumerate(P):
            m = [f for f in os.listdir(d) if f.lower().startswith(f"{i:02d}_")]
            if not m: raise SystemExit(f"missing {i:02d}_{p['key']}.wav")
            files.append(os.path.join(d, m[0]))
        b = pack(opt("--name", "Custom"), opt("--lang", "xx"), opt("--native", ""), clips_from_files(files))
        out = opt("-o", "voice.cvp"); open(out, "wb").write(b); report(unpack(b), out)
        return
    if cmd == "info":
        p = unpack(open(a[1], "rb").read()); report(p, a[1])
        for i, c in enumerate(p["clips"]): print(f"  {i:2} {P[i]['key']:<11} {len(c) * 2 / RATE:5.2f} s")
        return
    if cmd == "play":
        p = unpack(open(a[1], "rb").read()); d = opt("-o", "voice_wav"); os.makedirs(d, exist_ok=True)
        for i, c in enumerate(p["clips"]):
            s = adpcm_decode(c)
            w = wave.open(os.path.join(d, f"{i:02d}_{P[i]['key']}.wav"), "wb"); w.setnchannels(1); w.setsampwidth(2); w.setframerate(RATE)
            w.writeframes(struct.pack(f"<{len(s)}h", *[v * 16 for v in s])); w.close()
        print(f"{d}: {N} WAV files")
        return
    if cmd == "extract":
        img = open(a[1], "rb").read(); lang = int(opt("--lang", "0"))
        base = 0x4C if lang == 0 else 0x10
        clips = []
        for i in range(N):
            L, o = struct.unpack_from("<II", img, 0x200000 + 8 * (base + i - 0x10))
            clips.append(img[0x180000 + o:0x180000 + o + L])
        b = pack("English" if lang == 0 else "Chinese", "en" if lang == 0 else "zh", "English" if lang == 0 else "中文", clips)
        out = opt("-o", "factory_%d.cvp" % lang); open(out, "wb").write(b); report(unpack(b), out)
        return
    raise SystemExit(__doc__)


if __name__ == "__main__":
    try: sys.stdout.reconfigure(encoding="utf-8", errors="replace")
    except Exception: pass
    main(sys.argv[1:])
