#!/usr/bin/env python3
"""Generate a Linear Advance K-factor test plate for this Ender 3 Pro.

Usage: python3 tools/k_factor_pattern.py [--k-start 0] [--k-end 1.0] [--k-step 0.05] [-o FILE]

What it prints (about 12 minutes):
- A solid one-layer base plate, printed slowly so it sticks even on a worn bed.
  Everything else sits on it, so the whole test peels off as one piece.
- A row of chevrons ("<" shapes) on top of the base, 4 layers tall, one per K
  value, K increasing from left to right. Each chevron is printed fast along
  the arms and has to slow down hard at the tip, which is where pressure shows.
- Raised numbers above every 0.1 of K, showing K x 10: 0 1 2 ... 9 10, so "3"
  is K = 0.3. Each number sits above the open end of its chevron's top arm;
  follow that arm down to its tip. Unlabelled chevrons are the 0.05 steps.
- The LCD shows the layer and the K of the chevron being printed.

How to read it: look straight down at the tips (the left points), with one
light from the side. A phone photo from above, close up, works well.
- K too low: the tip bulges (a blob at the corner), and the arm just after the
  tip is a bit thin.
- K too high: the tip is rounded, pinched or has a gap; the arms look starved
  right after the tip.
- Best K: the sharpest, cleanest tip with arms of even width. If two neighbours
  look equally good, pick the lower one.

Defaults match the Cura profile that printed well on this printer: PLA 210/65 C,
flow 90 %, 6.5 mm retraction at 35 mm/s, and the firmware's 500 mm/s^2.
"""
import argparse
import math

FILAMENT_D = 1.75
FIL_AREA = math.pi * (FILAMENT_D / 2) ** 2
LAYER = 0.2
BASE_W = 0.48                 # base plate line width
LINE_W = 0.45                 # chevron / label line width
TEST_LAYERS = 4               # chevron layers on top of the base
LABEL_LAYERS = TEST_LAYERS    # number layers on top of the base
ARM = 12.0                    # chevron arm: 12 mm across, 12 mm up/down (45 degrees)
LINES_PER_CHEVRON = 3
PITCH = 4.0                   # chevron to chevron, mm
DIGIT_W, DIGIT_H = 3.0, 5.0
MARGIN = 3.0
BED_X, BED_Y = 220.0, 220.0

# 7-segment digits: segments as pairs of (x, y) in units of the digit box
_P = {"TL": (0, 1), "TR": (1, 1), "ML": (0, .5), "MR": (1, .5), "BL": (0, 0), "BR": (1, 0)}
_SEG = {"a": ("TL", "TR"), "b": ("TR", "MR"), "c": ("MR", "BR"), "d": ("BL", "BR"),
        "e": ("ML", "BL"), "f": ("TL", "ML"), "g": ("ML", "MR")}
_DIGITS = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd",
           "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg"}


def label_for(k):
    """K x 10, which is always a whole number on a label: 0.3 -> '3', 1.0 -> '10'"""
    return str(int(round(k * 10)))


def label_strokes(text, x, y):
    """Line segments for text whose bottom-left corner is (x, y)."""
    segs = []
    for ch in text:
        if ch == ".":
            segs.append(((x + 0.2, y), (x + 0.8, y)))
            x += 1.4
            continue
        for s in _DIGITS[ch]:
            (ax, ay), (bx, by) = _P[_SEG[s][0]], _P[_SEG[s][1]]
            segs.append(((x + ax * DIGIT_W, y + ay * DIGIT_H), (x + bx * DIGIT_W, y + by * DIGIT_H)))
        x += DIGIT_W + 1.2
    return segs


def label_width(text):
    return sum(1.4 if c == "." else DIGIT_W + 1.2 for c in text) - 1.2


def chain(segs):
    """Order segments into polylines, greedily, to keep travel short."""
    segs = list(segs)
    paths, cur = [], None
    while segs:
        best = None
        for i, (a, b) in enumerate(segs):
            for p, q in ((a, b), (b, a)):
                d = 0 if cur is None else math.dist(cur, p)
                if best is None or d < best[0]:
                    best = (d, i, p, q)
        d, i, p, q = best
        segs.pop(i)
        if cur is not None and d < 1e-6:
            paths[-1].append(q)
        else:
            paths.append([p, q])
        cur = q
    return paths


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--k-start", type=float, default=0.0)
    ap.add_argument("--k-end", type=float, default=1.0)
    ap.add_argument("--k-step", type=float, default=0.05)
    ap.add_argument("--hotend", type=int, default=210)
    ap.add_argument("--bed", type=int, default=65)
    ap.add_argument("--flow", type=float, default=0.90, help="extrusion multiplier (0.90 = Cura flow 90%%)")
    ap.add_argument("--fast", type=float, default=50, help="chevron speed, mm/s")
    ap.add_argument("--base-speed", type=float, default=25, help="base plate speed, mm/s")
    ap.add_argument("--retract", type=float, default=6.5, help="retraction, mm")
    ap.add_argument("--retract-speed", type=float, default=35, help="mm/s")
    ap.add_argument("-o", "--output", default="calibration/kfactor.gcode")
    a = ap.parse_args()

    n = int(round((a.k_end - a.k_start) / a.k_step)) + 1
    ks = [round(a.k_start + i * a.k_step, 4) for i in range(n)]

    # Layout, relative to the first chevron's tip at (0, 0)
    chev_w = (n - 1) * PITCH + ARM + (LINES_PER_CHEVRON - 1) * LINE_W
    label_y = ARM + 2.0
    labels = [(k, label_for(k)) for k in ks if abs(k * 10 - round(k * 10)) < 1e-6]
    lab_right = max([ks.index(k) * PITCH + ARM + label_width(t) / 2 for k, t in labels] + [chev_w])
    lab_left = min([ks.index(k) * PITCH + ARM - label_width(t) / 2 for k, t in labels] + [0.0])
    x_min, x_max = lab_left - MARGIN, lab_right + MARGIN
    y_min, y_max = -ARM - MARGIN, label_y + DIGIT_H + MARGIN
    ox = BED_X / 2 - (x_min + x_max) / 2
    oy = BED_Y / 2 - (y_min + y_max) / 2
    bx0, bx1, by0, by1 = x_min + ox, x_max + ox, y_min + oy, y_max + oy
    assert bx0 > 10 and bx1 < BED_X - 5 and by0 > 10 and by1 < BED_Y - 5, "pattern too big for the bed"

    out = []
    w = out.append
    pos = [0.0, 0.0]
    z = [0.0]
    retracted = [False]
    f_ret = a.retract_speed * 60
    f_travel = 150 * 60

    def e_per_mm(width):
        return LAYER * width / FIL_AREA * a.flow

    def retract():
        if not retracted[0]:
            w(f"G1 E-{a.retract} F{f_ret:.0f}")
            retracted[0] = True

    def travel(x, y, retract_if_far=True):
        """Move to (x, y) and leave the nozzle primed, ready to print there."""
        far = math.dist(pos, (x, y)) > 2.0
        if far and retract_if_far:
            retract()
        if retracted[0]:
            w(f"G1 Z{z[0] + 0.4:.2f} F600")
        w(f"G0 X{x:.3f} Y{y:.3f} F{f_travel}")
        if retracted[0]:
            w(f"G1 Z{z[0]:.2f} F600")
            w(f"G1 E{a.retract} F{f_ret:.0f}")
            retracted[0] = False
        pos[:] = [x, y]

    def extrude(x, y, speed, width):
        d = math.dist(pos, (x, y))
        w(f"G1 X{x:.3f} Y{y:.3f} E{d * e_per_mm(width):.5f} F{speed * 60:.0f}")
        pos[:] = [x, y]

    def set_z(nz):
        z[0] = nz
        w(f"G1 Z{nz:.2f} F600")

    w(f"; Linear Advance K-factor plate, K {ks[0]:.2f}..{ks[-1]:.2f} step {a.k_step:.2f}, {n} chevrons")
    w(f"; left = K {ks[0]:.2f}, right = K {ks[-1]:.2f}; numbers above every 0.1")
    w(f"; base {bx1 - bx0:.0f} x {by1 - by0:.0f} mm at X{bx0:.1f}..{bx1:.1f} Y{by0:.1f}..{by1:.1f}")
    w(f"; flow {a.flow:.2f}, chevrons {a.fast} mm/s, generated by tools/k_factor_pattern.py")
    w("M117 K-factor plate")
    w(f"M140 S{a.bed}")
    w(f"M104 S{min(175, a.hotend)}")
    w("G28")
    w("G90")
    w("M83 ; relative extrusion")
    w("G1 Z5 F600")
    w(f"M190 S{a.bed}")
    w(f"M109 S{a.hotend}")
    w("M900 K0")
    w("M107")
    # Prime line at the left edge, like the Cura start G-code
    w("G1 X0.1 Y20 Z0.3 F5000")
    w("G1 X0.1 Y200 F1500 E15")
    w("G1 X0.4 Y200 F5000")
    w("G1 X0.4 Y20 F1500 E15")
    pos[:] = [0.4, 20.0]
    z[0] = 0.3
    retract()
    w("G1 Z1 F600")

    # --- Layer 1: base plate, outline then lines along X, K = 0
    w("; --- base plate")
    w("M117 Base plate")
    z[0] = LAYER
    w(f"G0 X{bx0:.3f} Y{by0:.3f} F{f_travel}")
    pos[:] = [bx0, by0]
    set_z(LAYER)
    w(f"G1 E{a.retract} F{f_ret:.0f}")
    retracted[0] = False
    for x, y in ((bx1, by0), (bx1, by1), (bx0, by1), (bx0, by0)):
        extrude(x, y, a.base_speed, BASE_W)
    step = BASE_W * 0.95
    y = by0 + step
    left = True
    travel(bx0 + step, y, retract_if_far=False)
    while y < by1 - step / 2:
        xa, xb = (bx0 + step, bx1 - step) if left else (bx1 - step, bx0 + step)
        if math.dist(pos, (xa, y)) > 1e-6:
            extrude(xa, y, a.base_speed, BASE_W)
        extrude(xb, y, a.base_speed, BASE_W)
        y += step
        left = not left

    # --- Layers 2..: numbers, then chevrons
    w("M106 S255")
    label_paths = []
    for k, t in labels:
        cx = ks.index(k) * PITCH + ARM + ox
        label_paths += chain(label_strokes(t, cx - label_width(t) / 2, label_y + oy))

    for layer in range(TEST_LAYERS):
        lnum = layer + 2
        w(f"; --- layer {lnum}")
        # Retract before anything that waits for moves to finish (M900 does), so the
        # nozzle never sits still under pressure; prime again at the next print start.
        retract()
        set_z(LAYER * lnum)
        if layer < LABEL_LAYERS:
            w(f"M117 L{lnum}/{TEST_LAYERS + 1} numbers")
            w("M900 K0")
            for path in label_paths:
                travel(*path[0], retract_if_far=math.dist(pos, path[0]) > 4)
                for p in path[1:]:
                    extrude(*p, 15, LINE_W)
        for i, k in enumerate(ks):
            tx, ty = i * PITCH + ox, oy
            retract()
            w(f"M117 L{lnum}/{TEST_LAYERS + 1} K={k:.2f}")
            w(f"M900 K{k:.3f}")
            for j in range(LINES_PER_CHEVRON):
                dx = j * LINE_W
                top = (tx + ARM + dx, ty + ARM)
                tip = (tx + dx, ty)
                bot = (tx + ARM + dx, ty - ARM)
                a0, a1 = (top, bot) if j % 2 == 0 else (bot, top)
                if j == 0:
                    travel(*a0)
                else:
                    extrude(*a0, a.fast, LINE_W)
                extrude(*tip, a.fast, LINE_W)
                extrude(*a1, a.fast, LINE_W)

    retract()
    w("M900 K0 ; back to K = 0 until you set your value")
    w("M107")
    w("M104 S0")
    w("M140 S0")
    w(f"G1 Z{z[0] + 10:.2f} F600")
    w("G1 X0 Y200 F6000 ; present the bed")
    w("M84")
    w("M117 K plate done")
    with open(a.output, "w") as fh:
        fh.write("\n".join(out) + "\n")
    print(f"Wrote {a.output}: {n} chevrons K {ks[0]:.2f}..{ks[-1]:.2f}, "
          f"base {bx1 - bx0:.0f} x {by1 - by0:.0f} mm, labels {' '.join(t for _, t in labels)}")


if __name__ == "__main__":
    main()
