# Contact sheet: all screens on one dark background, 2 columns, captions underneath
import zlib, struct
from screens import SCREENS
from lcd import FONT
scale, gap, pad, cap = 3, 1, 24, 28
names = list(SCREENS)
cols = 2; rows = (len(names) + 1) // 2
cw, ch = 128*scale, 64*scale
W = cols*cw + (cols+1)*pad; H = rows*(ch+cap) + (rows+1)*pad
img = [[(30,30,34)]*W for _ in range(H)]
def put_text(x, base, t, color, sc=2):
    for c in t:
        g = FONT.get(ord(c), FONT[32])
        for r, row in enumerate(g["rows"]):
            yu = -(g["h"] + g["yo"] - 1 - r)
            for col, b in enumerate(row):
                if b:
                    for dy in range(sc):
                        for dx in range(sc):
                            yy, xx = base + yu*sc - (sc-1) + dy, x + (g["xo"]+col)*sc + dx
                            if 0 <= yy < H and 0 <= xx < W: img[yy][xx] = color
        x += g["dw"]*sc
on, off, bgc = (232,240,255), (40,84,214), (24,60,170)
for i, n in enumerate(names):
    cx = pad + (i % cols)*(cw+pad); cy = pad + (i // cols)*(ch+cap+pad)
    px = SCREENS[n].px
    for y in range(ch):
        for x in range(cw):
            iy, ix = y % scale, x % scale
            img[cy+y][cx+x] = bgc if (iy >= scale-gap or ix >= scale-gap) else (on if px[y//scale][x//scale] else off)
    put_text(cx, cy + ch + 20, n.split("-",1)[1].upper().replace("-", " "), (200,200,205))
raw = bytearray()
for row in img:
    raw.append(0)
    for c in row: raw += bytes(c)
def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t+d) & 0xffffffff)
open("lcd-mockups.png", "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))
print(W, H)
