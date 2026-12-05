"""Contact sheet of mockups: python3 sheet.py [module] [out.png]  (default: screens -> lcd-mockups.png)"""
import sys, zlib, struct, importlib
from lcd import FONT

def make_sheet(screens, out, scale=3, gap=1, pad=24, cap=28, cols=2):
    names = list(screens)
    rows = (len(names) + cols - 1) // cols
    cw, ch = 128 * scale, 64 * scale
    W = cols * cw + (cols + 1) * pad; H = rows * (ch + cap) + (rows + 1) * pad
    img = [[(30, 30, 34)] * W for _ in range(H)]
    def put_text(x, base, t, color, sc=2):
        for c in t:
            g = FONT.get(ord(c), FONT[32])
            for r, row in enumerate(g["rows"]):
                yu = -(g["h"] + g["yo"] - 1 - r)
                for col, b in enumerate(row):
                    if b:
                        for dy in range(sc):
                            for dx in range(sc):
                                yy, xx = base + yu * sc - (sc - 1) + dy, x + (g["xo"] + col) * sc + dx
                                if 0 <= yy < H and 0 <= xx < W: img[yy][xx] = color
            x += g["dw"] * sc
    on, off, bgc = (232, 240, 255), (40, 84, 214), (24, 60, 170)
    for i, n in enumerate(names):
        cx = pad + (i % cols) * (cw + pad); cy = pad + (i // cols) * (ch + cap + pad)
        px = screens[n].px
        for y in range(ch):
            for x in range(cw):
                iy, ix = y % scale, x % scale
                img[cy + y][cx + x] = bgc if (iy >= scale - gap or ix >= scale - gap) else (on if px[y // scale][x // scale] else off)
        put_text(cx, cy + ch + 20, n.split("-", 1)[1].upper().replace("-", " "), (200, 200, 205))
    raw = bytearray()
    for row in img:
        raw.append(0)
        for c in row: raw += bytes(c)
    def chunk(t, d): return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", W, H, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b""))
    print(out, W, H)

if __name__ == "__main__":
    mod = importlib.import_module(sys.argv[1] if len(sys.argv) > 1 else "screens")
    make_sheet(mod.SCREENS, sys.argv[2] if len(sys.argv) > 2 else "lcd-mockups.png")
