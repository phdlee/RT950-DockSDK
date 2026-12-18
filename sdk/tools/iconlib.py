"""iconlib.py - app / entry icon glyphs (40 x 40, 4 bit coverage, 800 bytes) and RGB565 colours for mkcpk.py.
Same algorithm as the CEC App Store mkcap.py (the Dock draws the same rounded tile)."""
import os

def rgb565(v):
    if isinstance(v, int): return v & 0xFFFF
    v = v.lstrip("#"); r, g, b = int(v[0:2], 16), int(v[2:4], 16), int(v[4:6], 16)
    return ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)


def is_colour_png(im):
    """a PNG is a full colour icon when its visible pixels have colour (not a white / grey glyph) or it has no transparency
    and no black background (a picture filling the square)"""
    from PIL import Image
    small = im.convert("RGBA").resize((58, 58), Image.LANCZOS)
    sat = 0; vis = 0; opaque_light_edge = 0
    for y in range(58):
        for x in range(58):
            r, g, b, a = small.getpixel((x, y))
            if a < 128: continue
            vis += 1
            if max(r, g, b) - min(r, g, b) > 40: sat += 1
    if vis and sat > vis * 0.05: return True
    alpha_min = im.convert("RGBA").getchannel("A").getextrema()[0]
    if alpha_min == 255:
        c = small.convert("RGB").getpixel((29, 2))
        if max(c) > 60: return True          # opaque and the background is not black: a picture
    return False


def load_icon_rgb(path, bg="#294A7B"):
    """58 x 58 RGB565 little endian (6728 bytes): the PNG scaled to fill the tile (kept square, centred) over the tile colour
    bg. The radio rounds the corners and draws the selection frame itself, so draw the picture edge to edge."""
    from PIL import Image
    im = Image.open(path).convert("RGBA")
    w, h = im.size; n = max(w, h)
    sq = Image.new("RGBA", (n, n), (0, 0, 0, 0)); sq.paste(im, ((n - w) // 2, (n - h) // 2))
    sq = sq.resize((58, 58), Image.LANCZOS)
    v = bg.lstrip("#") if isinstance(bg, str) else "%06X" % bg
    base = Image.new("RGBA", (58, 58), (int(v[0:2], 16), int(v[2:4], 16), int(v[4:6], 16), 255))
    base.alpha_composite(sq)
    out = bytearray()
    for y in range(58):
        for x in range(58):
            r, g, b, _ = base.getpixel((x, y))
            c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3)
            out += bytes((c & 255, c >> 8))
    return bytes(out)


def load_icon(path, style="auto", bg="#294A7B"):
    """an icon for mkcpk: 800 bytes (40 x 40 glyph, drawn in icon_fg on icon_bg) or 6728 bytes (58 x 58 full colour).
    style: "glyph", "color" or "auto" (a PNG with colours / an opaque picture -> color, else glyph; icon.txt -> glyph)"""
    if path.lower().endswith(".png") and style != "glyph":
        from PIL import Image
        if style == "color" or is_colour_png(Image.open(path)): return load_icon_rgb(path, bg)
    return load_glyph(path)


def load_glyph(path):
    """40 x 40 coverage mask, 4 bits per pixel (800 bytes, high nibble = left pixel), the glyph of the app icon (the radio draws it in icon_fg on a rounded
    tile in icon_bg). Sources: a PNG (white glyph on a transparent or black background, any size, kept square: it is shrunk with a good filter, so draw it big),
    or the old 32 x 32 text art (icon.txt, '#' = ink): upscaled and smoothed, so old icons look much better than before."""
    from PIL import Image, ImageFilter
    if path.lower().endswith(".png"):
        im = Image.open(path).convert("RGBA")
        a = im.getchannel("A")
        cov = a if a.getextrema()[0] < 255 else im.convert("L")
        w, h = cov.size
        n = max(w, h)
        sq = Image.new("L", (n, n), 0); sq.paste(cov, ((n - w) // 2, (n - h) // 2))
        cov = sq.resize((40, 40), Image.LANCZOS)
    else:
        lines = open(path, encoding="utf-8").read().splitlines()
        art = Image.new("L", (32, 32), 0)
        for y in range(32):
            for x in range(32):
                if (lines[y][x] if y < len(lines) and x < len(lines[y]) else " ") in "#X@*": art.putpixel((x, y), 255)
        big = art.resize((256, 256), Image.NEAREST).filter(ImageFilter.GaussianBlur(4.0))
        cov = big.resize((40, 40), Image.LANCZOS).point(lambda v: max(0, min(255, int((v - 50) * 255 / 130))))
    out = bytearray()
    for y in range(40):
        for x in range(0, 40, 2):
            a = (cov.getpixel((x, y)) * 15 + 127) // 255
            b = (cov.getpixel((x + 1, y)) * 15 + 127) // 255
            out.append(a << 4 | b)
    return bytes(out)
