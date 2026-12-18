"""
lz4pack.py - LZ4 block compressor / decompressor for CEC apps and data (standard LZ4 *block* format, no frame header).

  python -I lz4pack.py c  in.bin out.lz4      compress
  python -I lz4pack.py d  in.lz4 out.bin RAWSIZE   decompress (the raw size is not stored in a block)
  python -I lz4pack.py t  file                 round trip + ratio

Why LZ4: the decoder is about 100 bytes of Thumb code and runs several times faster than the SPI flash can deliver the bytes,
so packing is "free" in speed and still saves SPI space (apps, skins, images, text tables). The host has the same decoder
(api->lz4_decode, host src/app/lz4.c). The compressor here is a hash-chain matcher with one-step lazy matching: smaller than the
reference `lz4 -1`, about 10-25 % smaller output than greedy, still plain LZ4 that any decoder reads.
"""
import sys

MINMATCH, MFLIMIT, LASTLITERALS = 4, 12, 5


def compress(data, max_offset=65535, depth=48):
    n = len(data)
    out = bytearray()
    if n == 0:
        return bytes([0])
    head = {}
    prev = [-1] * n

    def h4(i):
        return data[i] | data[i + 1] << 8 | data[i + 2] << 16 | data[i + 3] << 24

    def insert(i):
        if i + 4 <= n:
            k = h4(i)
            prev[i] = head.get(k, -1)
            head[k] = i

    def find(i):
        if i + MFLIMIT > n:
            return 0, 0
        k = h4(i)
        cand = head.get(k, -1)
        best_len, best_off = 0, 0
        limit = n - LASTLITERALS
        tries = depth
        while cand >= 0 and i - cand <= max_offset and tries:
            l = 0
            while i + l < limit and data[cand + l] == data[i + l]:
                l += 1
            if l >= MINMATCH and l > best_len:
                best_len, best_off = l, i - cand
                if i + l >= limit:
                    break
            cand = prev[cand]
            tries -= 1
        return best_len, best_off

    def emit(lits_start, lits_end, mlen, off):
        ll = lits_end - lits_start
        tok = (min(ll, 15) << 4) | (min(mlen - MINMATCH, 15) if mlen else 0)
        out.append(tok)
        if ll >= 15:
            r = ll - 15
            while r >= 255:
                out.append(255); r -= 255
            out.append(r)
        out.extend(data[lits_start:lits_end])
        if mlen:
            out.append(off & 255); out.append(off >> 8)
            if mlen - MINMATCH >= 15:
                r = mlen - MINMATCH - 15
                while r >= 255:
                    out.append(255); r -= 255
                out.append(r)

    i = anchor = 0
    while i + MFLIMIT <= n:
        l, off = find(i)
        if l:
            insert(i)
            # lazy: a longer match one byte later wins
            l2, off2 = find(i + 1) if i + 1 + MFLIMIT <= n else (0, 0)
            if l2 > l + 1:
                i += 1
                l, off = l2, off2
                insert(i)
            emit(anchor, i, l, off)
            for k in range(i + 1, min(i + l, n - 3)):
                insert(k)
            i += l
            anchor = i
        else:
            insert(i)
            i += 1
    emit(anchor, n, 0, 0)                       # last literals
    return bytes(out)


def decompress(src, rawsize):
    out = bytearray()
    i = 0
    n = len(src)
    while i < n:
        tok = src[i]; i += 1
        ll = tok >> 4
        if ll == 15:
            while True:
                b = src[i]; i += 1; ll += b
                if b != 255: break
        out += src[i:i + ll]; i += ll
        if i >= n: break
        off = src[i] | src[i + 1] << 8; i += 2
        ml = tok & 15
        if ml == 15:
            while True:
                b = src[i]; i += 1; ml += b
                if b != 255: break
        ml += MINMATCH
        if off == 0 or off > len(out): raise ValueError("bad offset")
        for _ in range(ml):
            out.append(out[-off])
    if len(out) != rawsize: raise ValueError(f"size {len(out)} != {rawsize}")
    return bytes(out)


if __name__ == "__main__":
    a = sys.argv[1:]
    if len(a) == 3 and a[0] == "c":
        d = open(a[1], "rb").read(); c = compress(d); open(a[2], "wb").write(c); print(f"{len(d)} -> {len(c)} ({len(c) * 100 // max(1, len(d))} %)")
    elif len(a) == 4 and a[0] == "d":
        open(a[2], "wb").write(decompress(open(a[1], "rb").read(), int(a[3])))
    elif len(a) == 2 and a[0] == "t":
        d = open(a[1], "rb").read(); c = compress(d); assert decompress(c, len(d)) == d; print(f"{a[1]}: {len(d)} -> {len(c)} ({len(c) * 100 // max(1, len(d))} %) round trip ok")
    else:
        print(__doc__)
