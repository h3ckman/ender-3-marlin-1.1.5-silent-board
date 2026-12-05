#!/usr/bin/env python3
"""K-factor test, raised: Marlin's Linear Advance K-factor line test, printed on a base plate.

For this Ender 3 Pro (Bowden, 500 mm/s^2). Based on Marlin's own K-factor generator,
https://marlinfw.org/tools/lin_advance/k-factor.html (same slow-fast-slow line method),
with the lines raised 3 layers on a solid base plate, numbered, and retracted before
each M900 so the nozzle never waits under pressure.

Usage: python3 tools/k_factor_raised.py [--k-start 0] [--k-end 1.2] [--k-step 0.1] [-o FILE]

Why lines and not chevrons: on a Bowden printer at 500 mm/s^2 the pressure in the
tube takes a long time to catch up (K ~ 0.5 s means ~25 mm of line at 50 mm/s), so
the effect of K is spread along a whole stretch of line, not concentrated at a
corner. A chevron tip doesn't show it; a sudden speed change on a long line does.
This is Marlin's own K-factor method, printed on a base plate and 3 layers tall
so it sticks, can be peeled off, and is readable.

What it prints (about 12 minutes):
- A solid one-layer base plate.
- One raised line per K value, K increasing from the front (bottom) to the back.
  Every line is printed left to right: 20 mm slow, 40 mm fast, 20 mm slow.
- The K value x 10 next to each line on the left: "3" means K = 0.3.
- The LCD shows the layer and K being printed. Tune -> Advance K shows the live
  value too.

How to read it: look at each line's fast middle part, where the speed jumps up
(20 mm from the left) and drops again (20 mm from the right).
- K too low: the fast part starts thin and ends with a thick bulge where it slows.
- K too high: the fast part starts thick and has a thin patch or gap where it slows.
- Best K: the line with the most even width through both speed changes.
The lowest and highest lines should look clearly wrong in opposite ways.

Defaults match the Cura profile that printed well on this printer: PLA 210/65 C,
flow 90 %, 6.5 mm retraction at 35 mm/s.
"""
import argparse
import math

FILAMENT_D = 1.75
FIL_AREA = math.pi * (FILAMENT_D / 2) ** 2
LAYER = 0.2
BASE_W = 0.6                  # base plate line width (wide, for a quicker base)
LINE_W = 0.45                 # test line / number line width
TEST_LAYERS = 3               # layers of test lines and numbers on top of the base
SEGMENTS = (20.0, 40.0, 20.0) # slow, fast, slow (mm)
SPACING = 6.0                 # line to line, mm
DIGIT_W, DIGIT_H = 2.7, 4.5
LABEL_GAP = 4.0               # numbers end this far left of the lines
MARGIN = 3.0
BED_X, BED_Y = 220.0, 220.0

# 7-segment digits: segments as pairs of (x, y) in units of the digit box
_P = {"TL": (0, 1), "TR": (1, 1), "ML": (0, .5), "MR": (1, .5), "BL": (0, 0), "BR": (1, 0)}
_SEG = {"a": ("TL", "TR"), "b": ("TR", "MR"), "c": ("MR", "BR"), "d": ("BL", "BR"),
        "e": ("ML", "BL"), "f": ("TL", "ML"), "g": ("ML", "MR")}
_DIGITS = {"0": "abcdef", "1": "bc", "2": "abged", "3": "abgcd", "4": "fgbc", "5": "afgcd",
           "6": "afgedc", "7": "abc", "8": "abcdefg", "9": "abcdfg"}


def label_for(k):
    """K x 10 when that's a whole number (0.3 -> '3'), else K x 100 (0.25 -> '25')."""
    t = k * 10
    return str(int(round(t))) if abs(t - round(t)) < 1e-6 else str(int(round(k * 100)))


def text_width(text):
    return len(text) * (DIGIT_W + 1.2) - 1.2


def label_strokes(text, x, y):
    """Line segments for text whose bottom-left corner is (x, y)."""
    segs = []
    for ch in text:
        for s in _DIGITS[ch]:
            (ax, ay), (bx, by) = _P[_SEG[s][0]], _P[_SEG[s][1]]
            segs.append(((x + ax * DIGIT_W, y + ay * DIGIT_H), (x + bx * DIGIT_W, y + by * DIGIT_H)))
        x += DIGIT_W + 1.2
    return segs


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
    ap.add_argument("--k-end", type=float, default=1.2)
    ap.add_argument("--k-step", type=float, default=0.1)
    ap.add_argument("--hotend", type=int, default=210)
    ap.add_argument("--bed", type=int, default=65)
    ap.add_argument("--flow", type=float, default=0.90, help="extrusion multiplier (0.90 = Cura flow 90%%)")
    ap.add_argument("--slow", type=float, default=15, help="slow speed, mm/s")
    ap.add_argument("--fast", type=float, default=75, help="fast speed, mm/s")
    ap.add_argument("--base-speed", type=float, default=30, help="base plate speed, mm/s")
    ap.add_argument("--retract", type=float, default=6.5, help="retraction, mm")
    ap.add_argument("--retract-speed", type=float, default=35, help="mm/s")
    ap.add_argument("-o", "--output", default="calibration/kfactor-raised.gcode")
    a = ap.parse_args()

    n = int(round((a.k_end - a.k_start) / a.k_step)) + 1
    ks = [round(a.k_start + i * a.k_step, 4) for i in range(n)]
    labels = [label_for(k) for k in ks]
    label_w = max(text_width(t) for t in labels)
    line_len = sum(SEGMENTS)

    # Layout: lines start at x = 0, line i at y = i * SPACING; numbers to the left
    x_min = -LABEL_GAP - label_w - MARGIN
    x_max = line_len + MARGIN
    y_min = -DIGIT_H / 2 - MARGIN
    y_max = (n - 1) * SPACING + DIGIT_H / 2 + MARGIN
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

    total_layers = TEST_LAYERS + 1
    w(f"; K-factor test, raised (Marlin K-factor line method on a base plate), K {ks[0]:.2f}..{ks[-1]:.2f} step {a.k_step:.2f}, {n} lines")
    w(f"; front line = K {ks[0]:.2f}, back line = K {ks[-1]:.2f}; number on the left = K x 10")
    w(f"; each line left to right: {SEGMENTS[0]:.0f} mm at {a.slow} mm/s, {SEGMENTS[1]:.0f} mm at {a.fast} mm/s, "
      f"{SEGMENTS[2]:.0f} mm at {a.slow} mm/s")
    w(f"; base {bx1 - bx0:.0f} x {by1 - by0:.0f} mm, flow {a.flow:.2f}; generated by tools/k_factor_raised.py")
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
    w(f"M117 L1/{total_layers} base plate")
    z[0] = LAYER
    w(f"G0 X{bx0:.3f} Y{by0:.3f} F{f_travel}")
    pos[:] = [bx0, by0]
    set_z(LAYER)
    w(f"G1 E{a.retract} F{f_ret:.0f}")
    retracted[0] = False
    for x, y in ((bx1, by0), (bx1, by1), (bx0, by1), (bx0, by0)):
        extrude(x, y, a.base_speed * 0.66, BASE_W)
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

    # --- Layers 2..: numbers, then the K lines (front to back, always left to right)
    w("M106 S255")
    label_paths = []
    for i, t in enumerate(labels):
        lx = ox - LABEL_GAP - text_width(t)
        label_paths += chain(label_strokes(t, lx, oy + i * SPACING - DIGIT_H / 2))

    for layer in range(TEST_LAYERS):
        lnum = layer + 2
        w(f"; --- layer {lnum}")
        # Retract before anything that waits for moves to finish (M900 does), so the
        # nozzle never sits still under pressure; prime again at the next print start.
        retract()
        set_z(LAYER * lnum)
        w(f"M117 L{lnum}/{total_layers} numbers")
        w("M900 K0")
        for path in label_paths:
            travel(*path[0], retract_if_far=math.dist(pos, path[0]) > 4)
            for p in path[1:]:
                extrude(*p, 15, LINE_W)
        for i, k in enumerate(ks):
            y = oy + i * SPACING
            retract()
            w(f"M117 L{lnum}/{total_layers} K={k:.2f}")
            w(f"M900 K{k:.3f}")
            travel(ox, y)
            x = ox
            for length, speed in zip(SEGMENTS, (a.slow, a.fast, a.slow)):
                x += length
                extrude(x, y, speed, LINE_W)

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
    print(f"Wrote {a.output}: {n} lines K {ks[0]:.2f}..{ks[-1]:.2f}, "
          f"base {bx1 - bx0:.0f} x {by1 - by0:.0f} mm, labels {' '.join(labels)}")


if __name__ == "__main__":
    main()
