import json, zlib, struct
FONT = {int(k): v for k, v in json.load(open("font.json")).items()}
DEG = "\x09"
class LCD:
    W, H = 128, 64
    def __init__(s): s.px = [[0]*s.W for _ in range(s.H)]
    def set(s, x, y, v=1):
        if 0 <= x < s.W and 0 <= y < s.H: s.px[y][x] = v
    def box(s, x, y, w, h, v=1):
        for j in range(h):
            for i in range(w): s.set(x+i, y+j, v)
    def frame(s, x, y, w, h, v=1):
        for i in range(w): s.set(x+i, y, v); s.set(x+i, y+h-1, v)
        for j in range(h): s.set(x, y+j, v); s.set(x+w-1, y+j, v)
    def hline(s, x, y, w, v=1, dotted=False):
        for i in range(w):
            if not dotted or i % 2 == 0: s.set(x+i, y, v)
    def width(s, t, sc=1): return sum(FONT.get(ord(c), FONT[32])["dw"] for c in t) * sc
    def text(s, x, base, t, sc=1, v=1):
        for c in t:
            g = FONT.get(ord(c), FONT[32])
            for r, row in enumerate(g["rows"]):
                yu = -(g["h"] + g["yo"] - 1 - r)          # rows above the baseline are negative
                for col, b in enumerate(row):
                    if b: s.box(x + (g["xo"] + col)*sc, base + yu*sc - (sc-1), sc, sc, v)
            x += g["dw"] * sc
        return x
    def rtext(s, xr, base, t, sc=1, v=1): return s.text(xr - s.width(t, sc), base, t, sc, v)
    def ctext(s, xc, base, t, sc=1, v=1): return s.text(xc - s.width(t, sc)//2, base, t, sc, v)
    def bar(s, x, y, w, h, frac, ticks=0):
        s.frame(x, y, w, h); s.box(x+2, y+2, int((w-4)*frac), h-4)
        for k in range(1, ticks):
            tx = x + (w*k)//ticks
            if tx > x+2+int((w-4)*frac): s.set(tx, y+h-2); s.set(tx, y+1)
    def png(s, path, scale=5, gap=1, on=(232,240,255), off=(40,84,214), bg=(24,60,170)):
        Wp, Hp = s.W*scale, s.H*scale
        raw = bytearray()
        for y in range(Hp):
            raw.append(0)
            py, iy = y // scale, y % scale
            for x in range(Wp):
                px, ix = x // scale, x % scale
                c = bg if (iy >= scale-gap or ix >= scale-gap) else (on if s.px[py][px] else off)
                raw += bytes(c)
        def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
        open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", Wp, Hp, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))
