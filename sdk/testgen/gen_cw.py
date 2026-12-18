"""gen_cw.py - CW test audio: several CW signals at once (9600 Hz WAV), each its own tone, speed and text, plus noise.
   python -I sdk/testgen/gen_cw.py out.wav [seconds]"""
import math, random, struct, sys, wave

M = {'A': '.-', 'B': '-...', 'C': '-.-.', 'D': '-..', 'E': '.', 'F': '..-.', 'G': '--.', 'H': '....', 'I': '..', 'J': '.---', 'K': '-.-',
     'L': '.-..', 'M': '--', 'N': '-.', 'O': '---', 'P': '.--.', 'Q': '--.-', 'R': '.-.', 'S': '...', 'T': '-', 'U': '..-', 'V': '...-',
     'W': '.--', 'X': '-..-', 'Y': '-.--', 'Z': '--..', '0': '-----', '1': '.----', '2': '..---', '3': '...--', '4': '....-',
     '5': '.....', '6': '-....', '7': '--...', '8': '---..', '9': '----.', '/': '-..-.', '?': '..--..'}
FS = 9600


def keying(text, wpm, start, n):
    dit = int(FS * 1.2 / wpm); k = [0.0] * n; t = start
    for w in text.split(' '):
        for ch in w:
            for e in M[ch]:
                d = dit if e == '.' else 3 * dit
                for i in range(t, min(n, t + d)): k[i] = 1.0
                t += d + dit
            t += 2 * dit
        t += 4 * dit
    return k


secs = float(sys.argv[2]) if len(sys.argv) > 2 else 24
n = int(FS * secs)
SIG = [(600, 18, 0.30, 0.3, "CQ CQ DE K1ABC K1ABC K CQ CQ DE K1ABC K"),
       (1000, 24, 0.22, 1.0, "W2XYZ DE DL1QQ UR 599 599 BK TU 73"),
       (1500, 15, 0.26, 2.0, "TEST DE JA1CEC JA1CEC TEST")]
x = [0.0] * n
rnd = random.Random(1)
for hz, wpm, a, t0, txt in SIG:
    k = keying(txt, wpm, int(t0 * FS), n)
    env = 0.0
    for i in range(n):
        env += (k[i] - env) * 0.02                                    # soft edges
        x[i] += a * env * math.sin(2 * math.pi * hz * i / FS)
for i in range(n): x[i] += rnd.gauss(0, 0.03)
with wave.open(sys.argv[1], "wb") as w:
    w.setnchannels(1); w.setsampwidth(2); w.setframerate(FS)
    w.writeframes(b"".join(struct.pack("<h", max(-32767, min(32767, int(v * 32767)))) for v in x))
print(sys.argv[1], secs, "s")
