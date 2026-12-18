"""disk0put.py - put a file into the radio's disk0 (the Dock's TEMP file system, store/tmpfs.c) over the cable, without the Manager.
Used by docktest ({"disk0": {...}}) to give an emulator test its data files (sats.tle, satinfo.db ...).

    python -I disk0put.py COM55 <file> [name] [type]      (type: the TMP type number, e.g. 5 = TLE, 2 = data; default 2)

Layout: 100 sectors of 4 KB at 0x39B000; each one a 64 byte header (magic 'TF', id, seq, size on seq 0, type, name ...) and 4032
bytes of the file. Free sectors are erased (0xFFFF magic). A file of the same name is replaced only by deleting it on the radio
first (the Dock keeps the first one it finds): this tool refuses an existing name. Uncompressed (flags 0xFF)."""
import os, struct, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import cpkinstall

TMP_BASE, TMP_N, TMP_SEC, TMP_HDR = 0x39B000, 100, 4096, 64
PAY = TMP_SEC - TMP_HDR


def headers(radio):
    out = []
    for i in range(TMP_N):
        h = radio.spi_read(TMP_BASE + i * TMP_SEC, TMP_HDR)
        magic, fid, seq = struct.unpack_from("<HHH", h, 0)
        name = h[24:52].split(b"\0")[0].split(b"\xff")[0].decode(errors="replace")
        out.append((magic, fid, seq, name))
    return out


def put(radio, data, name, ftype=2, param=0, rate=0):        # param / rate: audio files (type 1 voice, 3 music: kbit/s, 8000 Hz)
    hs = headers(radio)
    if any(m == 0x5446 and s == 0 and n == name for m, _, s, n in hs): return "exists"
    free = [i for i, (m, _, _, _) in enumerate(hs) if m == 0xFFFF]
    need = max(1, (len(data) + PAY - 1) // PAY)
    if len(free) < need: raise IOError("disk0 full: %d free sectors, %d needed" % (len(free), need))
    fid = max([f for m, f, _, _ in hs if m == 0x5446] + [0]) + 1
    radio.a5_enter()
    try:
        for seq in range(need):
            hdr = bytearray(b"\xff" * TMP_HDR)
            struct.pack_into("<HHHH", hdr, 0, 0x5446, fid, seq, 0xFFFF)
            struct.pack_into("<I", hdr, 8, len(data) if seq == 0 else 0xFFFFFFFF)
            struct.pack_into("<BBH", hdr, 12, ftype, param, rate)
            nb = name.encode()[:27]; hdr[24:24 + 28] = nb + b"\0" * (28 - len(nb))
            body = data[seq * PAY:(seq + 1) * PAY]
            radio.a5_write(TMP_BASE + free[seq] * TMP_SEC, bytes(hdr) + body, TMP_SEC)
    finally:
        radio.a5_leave()                                      # the radio restarts and mounts disk0 again
    return "ok %d sectors, id %d" % (need, fid)


if __name__ == "__main__":
    r = cpkinstall.Radio(sys.argv[1])
    d = open(sys.argv[2], "rb").read()
    print(put(r, d, sys.argv[3] if len(sys.argv) > 3 else os.path.basename(sys.argv[2]), int(sys.argv[4]) if len(sys.argv) > 4 else 2))
