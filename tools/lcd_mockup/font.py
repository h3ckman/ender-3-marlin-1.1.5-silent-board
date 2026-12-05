import re, json, sys
src = open(sys.argv[1]).read()
m = re.search(r"ISO10646_1_5x7\[\d+\][^=]*=\s*\{(.*?)\};", src, re.S)   # first (reduced, AVR) variant
data = [int(x, 16) for x in re.findall(r"0x[0-9A-Fa-f]{2}", m.group(1))]
s8 = lambda b: b - 256 if b > 127 else b
start, end = data[10], data[11]
glyphs, p = {}, 17
for code in range(start, end + 1):
    if data[p] == 0xFF: p += 1; continue
    w, h, size, dw, xo, yo = data[p], data[p+1], data[p+2], data[p+3], s8(data[p+4]), s8(data[p+5])
    bpr = (w + 7) // 8
    bits = data[p+6:p+6+size]; p += 6 + size
    rows = []
    for r in range(h):
        row = 0
        for b in range(bpr): row = (row << 8) | bits[r*bpr + b]
        rows.append([(row >> (bpr*8 - 1 - c)) & 1 for c in range(w)])
    glyphs[code] = dict(w=w, h=h, dw=dw, xo=xo, yo=yo, rows=rows)
json.dump(glyphs, open("font.json", "w"))
print("glyphs", len(glyphs), "range", start, end)
for code in list(range(1, 32)):
    if code in glyphs:
        g = glyphs[code]; print(code, g["w"], g["h"], g["dw"])
        for r in g["rows"]: print("   ", "".join("#" if v else "." for v in r))
