#!/usr/bin/env python3
"""Two-post tower test for this Ender 3 Pro: temperature tower or retraction test.

Usage:
  python3 tools/tower_test.py temp    [--from 225] [--to 190] [--step 5] [-o FILE]
  python3 tools/tower_test.py retract [--temp 200] [--from 2] [--to 5] [--step 1] [-o FILE]
  python3 tools/tower_test.py flow    [--temp 200] [--from 4] [--to 18] [--step 2] [-o FILE]

The flow mode is a different print: see flow_test() below.

What it prints: two hollow square posts (15 mm, 2 walls) 30 mm apart on a one-layer
base plate. Every layer prints post A, retracts, travels across the gap, prints post B;
the next layer travels back. So every layer crosses the gap twice with a retraction,
the way a mini with sword, head and shield on one layer does.

The tower is split into bands of 5 mm. One setting changes per band:
- temp:    nozzle temperature, hottest at the bottom (225, 220, ... 190 by default).
           The change is sent at the start of the band without waiting, as Cura's
           tower scripts do; the hotend settles within the first few layers.
- retract: retraction distance, shortest at the bottom (2, 3, 4, 5 mm by default),
           at one temperature.
Each band after the first starts with a 2-layer groove (walls inset 0.5 mm), so you
can count bands from the bottom. The LCD shows the band being printed.

Every loop starts at the back-left corner of its post, so seam zits line up there,
like Cura's "Z seam: Back".

How to read it:
- Strings and hairs across the gap: less is better.
- Zits at the back-left corner (seam) and blobs on the walls: less is better.
- Layer bonding: try to snap a post wall by hand at each band. Too cold snaps easily.
- Surface: too hot looks glossy and droopy at the corners; too cold looks dull and rough.
Pick the coolest band that is still strong and smooth, or the shortest retraction
that leaves the gap clean.

Defaults match the "Alex's Minis v4" Cura profile: flow 95 %, outer wall 25 mm/s,
inner 35 mm/s, travel 150 mm/s, retraction 5 mm at 35 mm/s, bed 65 C, fan 100 %
from layer 2, no Z hop, minimum layer time 12 s (walls slow down to reach it, as in Cura). Layers are 0.2 mm (faster than 0.12; temperature and
retraction behave the same).
"""
import argparse
import math

FILAMENT_D = 1.75
FIL_AREA = math.pi * (FILAMENT_D / 2) ** 2
LAYER = 0.2
LINE_W = 0.4             # wall line width
BASE_W = 0.5
POST = 15.0              # post outer size, mm
GAP = 30.0               # gap between posts, mm
WALLS = 2
BAND_H = 5.0             # mm per band
GROOVE_LAYERS = 2
GROOVE_INSET = 0.5
BASE_MARGIN = 3.0
CX, CY = 110.0, 110.0    # centre of the pattern on the bed


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("mode", choices=("temp", "retract", "flow"))
    ap.add_argument("--from", dest="start", type=float, help="bottom band value (temp: 225, retract: 2)")
    ap.add_argument("--to", dest="end", type=float, help="top band value (temp: 190, retract: 5)")
    ap.add_argument("--step", type=float, help="change per band (temp: 5, retract: 1)")
    ap.add_argument("--temp", type=int, default=200, help="nozzle temperature for the retraction test")
    ap.add_argument("--retract", type=float, default=5.0, help="retraction for the temperature tower, mm")
    ap.add_argument("--retract-speed", type=float, default=35, help="mm/s")
    ap.add_argument("--bed", type=int, default=65)
    ap.add_argument("--flow", type=float, default=0.95, help="extrusion multiplier (0.95 = Cura flow 95%%)")
    ap.add_argument("--outer-speed", type=float, default=25)
    ap.add_argument("--inner-speed", type=float, default=35)
    ap.add_argument("--travel-speed", type=float, default=150)
    ap.add_argument("--min-layer-time", type=float, default=12, help="s; slows a layer down like Cura does")
    ap.add_argument("-o", "--output")
    a = ap.parse_args()
    if a.mode == "flow":
        return flow_test(a)

    if a.mode == "temp":
        start, end, step = a.start or 225, a.end or 190, abs(a.step or 5)
    else:
        start, end, step = a.start or 2, a.end or 5, abs(a.step or 1)
    sign = 1 if end >= start else -1
    n = int(round(abs(end - start) / step)) + 1
    values = [round(start + sign * i * step, 3) for i in range(n)]
    if a.mode == "temp":
        assert all(170 <= v <= 250 for v in values), "temperatures out of range"
        name = f"temp-tower-{int(min(values))}-{int(max(values))}"
        unit = "C"
    else:
        assert all(0 < v <= 8 for v in values), "retraction out of range"
        name = f"retraction-test-{a.temp}C"
        unit = "mm"
    out_path = a.output or f"calibration/{name}.gcode"

    layers_per_band = int(round(BAND_H / LAYER))
    total_layers = 1 + n * layers_per_band
    f_travel = a.travel_speed * 60
    f_ret = a.retract_speed * 60

    # Posts: A on the left, B on the right
    half = POST / 2
    ax, bx = CX - (GAP / 2 + half), CX + (GAP / 2 + half)
    posts = [(ax, CY), (bx, CY)]
    base = (ax - half - BASE_MARGIN, CY - half - BASE_MARGIN, bx + half + BASE_MARGIN, CY + half + BASE_MARGIN)

    out = []
    w = out.append
    st = {"x": 0.0, "y": 0.0, "z": 0.0, "retracted": 0.0, "time": 0.0, "e": 0.0}

    def e_per_mm(width):
        return LAYER * width / FIL_AREA * a.flow

    def retract(dist):
        if not st["retracted"]:
            w(f"G1 E-{dist:.2f} F{f_ret:.0f}")
            st["retracted"] = dist
            st["time"] += dist / a.retract_speed

    def prime():
        if st["retracted"]:
            w(f"G1 E{st['retracted']:.2f} F{f_ret:.0f}")
            st["time"] += st["retracted"] / a.retract_speed
            st["retracted"] = 0.0

    def move(x, y):
        d = math.hypot(x - st["x"], y - st["y"])
        w(f"G0 X{x:.3f} Y{y:.3f} F{f_travel:.0f}")
        st["x"], st["y"] = x, y
        st["time"] += d / a.travel_speed

    def extrude(x, y, speed, width):
        d = math.hypot(x - st["x"], y - st["y"])
        e = d * e_per_mm(width)
        w(f"G1 X{x:.3f} Y{y:.3f} E{e:.5f} F{speed * 60:.0f}")
        st["x"], st["y"] = x, y
        st["time"] += d / speed
        st["e"] += e

    def set_z(z):
        w(f"G1 Z{z:.2f} F600")
        st["z"] = z

    def square(cx, cy, size, speed, width):
        """One loop, starting and ending at the back-left corner, clockwise."""
        h = size / 2
        pts = [(cx - h, cy + h), (cx + h, cy + h), (cx + h, cy - h), (cx - h, cy - h), (cx - h, cy + h)]
        if math.hypot(pts[0][0] - st["x"], pts[0][1] - st["y"]) > 1e-6:
            move(*pts[0])
        prime()
        for p in pts[1:]:
            extrude(*p, speed, width)

    def layer_scale(inset):
        """Speed factor so a layer takes at least --min-layer-time, as Cura's minimum layer time does."""
        outer = POST - 2 * inset - LINE_W
        t = 0.0
        for i in range(WALLS):
            t += 4 * (outer - 2 * i * LINE_W) / (a.outer_speed if i == 0 else a.inner_speed)
        t *= len(posts)
        other = 2 * (GAP + POST) / a.travel_speed + 4 * a.retract / a.retract_speed   # Travel and retractions
        return min(1.0, t / max(a.min_layer_time - other, 0.1))

    def post(cx, cy, inset, retract_dist, scale=1.0):
        """Inner wall first, then the outer wall (Cura's default order)."""
        far = math.hypot(cx - st["x"], cy - st["y"]) > POST
        if far:
            retract(retract_dist)
        outer = POST - 2 * inset - LINE_W            # centre line of the outer wall
        for i in reversed(range(WALLS)):
            size = outer - 2 * i * LINE_W
            square(cx, cy, size, (a.outer_speed if i == 0 else a.inner_speed) * scale, LINE_W)

    title = (f"temperature tower {values[0]:g}..{values[-1]:g} C, retraction {a.retract:g} mm" if a.mode == "temp"
             else f"retraction test {values[0]:g}..{values[-1]:g} mm at {a.temp} C")
    w(f"; Two-post {title}; {n} bands of {BAND_H:g} mm, bottom band = {values[0]:g} {unit}")
    w(f"; bands from the bottom: {', '.join(f'{v:g}' for v in values)} {unit}; a groove starts every band after the first")
    w(f"; posts {POST:g} mm, {GAP:g} mm apart, {WALLS} walls, layer {LAYER} mm, flow {a.flow:.2f}, seam back-left")
    w("; generated by tools/tower_test.py")
    first_temp = int(values[0]) if a.mode == "temp" else a.temp
    w(f"M117 {name}")
    w(f"M140 S{a.bed}")
    w(f"M104 S{min(175, first_temp)}")
    w("G28")
    w("G90")
    w("M83 ; relative extrusion")
    w("G1 Z5 F600")
    w(f"M190 S{a.bed}")
    w(f"M109 S{first_temp}")
    w("M107")
    w("G1 X0.1 Y20 Z0.3 F5000")
    w("G1 X0.1 Y200 F1500 E15")
    w("G1 X0.4 Y200 F5000")
    w("G1 X0.4 Y20 F1500 E15")
    st.update(x=0.4, y=20.0, z=0.3)
    first_retract = a.retract if a.mode == "temp" else values[0]
    retract(first_retract)
    set_z(1.0)

    # --- Layer 1: base plate under both posts
    w("; --- layer 1: base plate")
    w(f"M117 L1/{total_layers} base")
    x0, y0, x1, y1 = base
    move(x0, y0)
    set_z(LAYER)
    prime()
    for p in ((x1, y0), (x1, y1), (x0, y1), (x0, y0)):
        extrude(*p, 20, BASE_W)
    sp = BASE_W * 0.95
    x = x0 + sp
    up = True
    move(x, y0 + sp)
    while x < x1 - sp / 2:
        ya, yb = (y0 + sp, y1 - sp) if up else (y1 - sp, y0 + sp)
        if math.hypot(x - st["x"], ya - st["y"]) > 1e-6:
            extrude(x, ya, 30, BASE_W)
        extrude(x, yb, 30, BASE_W)
        x += sp
        up = not up
    w("M106 S255")

    # --- Bands
    layer = 1
    for b, v in enumerate(values):
        temp = int(v) if a.mode == "temp" else a.temp
        rdist = a.retract if a.mode == "temp" else v
        w(f"; === band {b + 1}/{n}: {v:g} {unit}")
        if a.mode == "temp" and b:
            w(f"M104 S{temp}")
        for i in range(layers_per_band):
            layer += 1
            inset = GROOVE_INSET if (b and i < GROOVE_LAYERS) else 0.0
            w(f"; --- layer {layer}")
            # Layer change: retract, lift, then go to the first post of this layer
            retract(rdist)
            set_z(round(layer * LAYER, 2))
            if i == 0:
                w(f"M117 Band {b + 1}/{n} {v:g}{unit} L{layer}")
            scale = layer_scale(inset)
            for cx, cy in posts:            # Always A then B: the layer change crosses back
                post(cx, cy, inset, rdist, scale)

    retract(values[-1] if a.mode == "retract" else a.retract)
    w("M107")
    w("M104 S0")
    w("M140 S0")
    w(f"G1 Z{st['z'] + 10:.2f} F600")
    w("G1 X0 Y200 F6000 ; present the bed")
    w("M84")
    w(f"M117 {name} done")
    with open(out_path, "w") as fh:
        fh.write("\n".join(out) + "\n")
    print(f"Wrote {out_path}: {title}; bands {', '.join(f'{v:g}' for v in values)} {unit}; "
          f"{total_layers} layers, {total_layers * LAYER:.1f} mm tall; "
          f"~{st['time'] / 60:.0f} min of moves (plus heating), {st['e'] / 1000:.2f} m filament")


FLOW_D = 90.0            # cylinder diameter, mm (big, so curves don't limit speed at 500 mm/s^2)
FLOW_LAYER = 0.3
FLOW_W = 0.5             # single wall width
FLOW_BAND_H = 4.0
FLOW_SEGS = 120          # segments per turn (2.4 mm each)


def flow_test(a):
    """Maximum volumetric flow test: how much PLA per second the hotend can melt.

    A 90 mm single-wall cylinder printed as one continuous spiral (vase mode: no seam, no
    retractions). It rises in 4 mm bands; each band runs faster, so it melts more plastic
    per second: 4, 6, 8 ... 18 mm^3/s by default (flow multiplier included). Layers are
    0.3 mm and the wall 0.5 mm, so the top band is only ~126 mm/s, which the 500 mm/s^2
    acceleration can still reach on a 90 mm circle.

    How to read it: go up the wall until it changes. Thin or see-through lines, a rough or
    matte band, gaps between layers, or the extruder clicking mean the hotend can't keep up.
    The last band that still looks like the ones below it is the maximum; use about 80 %
    of it as the ceiling for every speed in a profile. Print it at the temperature you'll
    use: hotter melts faster.
    """
    start, end, step = a.start or 4, a.end or 18, abs(a.step or 2)
    n = int(round((end - start) / step)) + 1
    qs = [round(start + i * step, 3) for i in range(n)]
    name = f"flow-test-{a.temp}C"
    out_path = a.output or f"calibration/{name}.gcode"
    r = FLOW_D / 2
    seg = 2 * math.pi * r / FLOW_SEGS
    mm3_per_mm = FLOW_LAYER * FLOW_W * a.flow                 # what the hotend has to melt per mm of wall
    e_per_mm = FLOW_LAYER * FLOW_W / FIL_AREA * a.flow
    layers_per_band = int(round(FLOW_BAND_H / FLOW_LAYER))
    out = []
    w = out.append
    t = 0.0
    e_total = 0.0
    w(f"; Max volumetric flow test at {a.temp} C: {FLOW_D:g} mm single-wall spiral, layer {FLOW_LAYER} mm, wall {FLOW_W} mm, flow {a.flow:.2f}")
    w(f"; bands from the bottom (mm^3/s): {', '.join(f'{q:g}' for q in qs)}; {FLOW_BAND_H:g} mm each above a 1.2 mm base ring")
    w("; generated by tools/tower_test.py flow")
    w(f"M117 {name}")
    w(f"M140 S{a.bed}")
    w(f"M104 S{min(175, a.temp)}")
    w("G28")
    w("G90")
    w("M83 ; relative extrusion")
    w("G1 Z5 F600")
    w(f"M190 S{a.bed}")
    w(f"M109 S{a.temp}")
    w("M107")
    w("G1 X0.1 Y20 Z0.3 F5000")
    w("G1 X0.1 Y200 F1500 E15")
    w("G1 X0.4 Y200 F5000")
    w("G1 X0.4 Y20 F1500 E15")
    w(f"G1 E-{a.retract:.2f} F{a.retract_speed * 60:.0f}")
    w("G1 Z1 F600")

    def pt(radius, i):
        ang = 2 * math.pi * i / FLOW_SEGS
        return CX + radius * math.cos(ang), CY + radius * math.sin(ang)

    # Base: 4 layers of 3 concentric loops at 20-25 mm/s, so the tube sticks and starts round
    base_layers = 4
    for L in range(base_layers):
        z = 0.2 + L * FLOW_LAYER if L else 0.2
        h = 0.2 if L == 0 else FLOW_LAYER
        w(f"; --- base layer {L + 1}")
        x, y = pt(r + 2 * FLOW_W, 0)
        w(f"G0 X{x:.3f} Y{y:.3f} F6000")
        w(f"G1 Z{z:.2f} F600")
        if L == 0:
            w(f"G1 E{a.retract:.2f} F{a.retract_speed * 60:.0f}")
            w("M106 S0")
        elif L == 1:
            w("M106 S255")
        for k in (2, 1, 0):
            rad = r + k * FLOW_W
            if k != 2:
                x, y = pt(rad, 0)
                w(f"G1 X{x:.3f} Y{y:.3f} F1200")
            sl = 2 * math.pi * rad / FLOW_SEGS
            de = sl * h * FLOW_W / FIL_AREA * a.flow
            for i in range(1, FLOW_SEGS + 1):
                x, y = pt(rad, i)
                w(f"G1 X{x:.3f} Y{y:.3f} E{de:.5f} F{(20 if L == 0 else 25) * 60}")
                e_total += de
            t += 2 * math.pi * rad / (20 if L == 0 else 25)
    z0 = 0.2 + (base_layers - 1) * FLOW_LAYER
    # Spiral: Z rises continuously, one layer height per turn
    dz = FLOW_LAYER / FLOW_SEGS
    z = z0
    de = seg * e_per_mm
    for b, q in enumerate(qs):
        v = q / mm3_per_mm
        w(f"; === band {b + 1}/{n}: {q:g} mm^3/s = {v:.1f} mm/s")
        w(f"M117 Band {b + 1}/{n} {q:g}mm3/s {v:.0f}mm/s")
        for L in range(layers_per_band):
            for i in range(1, FLOW_SEGS + 1):
                z += dz
                x, y = pt(r, i)
                w(f"G1 X{x:.3f} Y{y:.3f} Z{z:.4f} E{de:.5f} F{v * 60:.0f}")
                e_total += de
            t += 2 * math.pi * r / v
    w(f"G1 E-{a.retract:.2f} F{a.retract_speed * 60:.0f}")
    w("M107")
    w("M104 S0")
    w("M140 S0")
    w(f"G1 Z{z + 10:.2f} F600")
    w("G1 X0 Y200 F6000 ; present the bed")
    w("M84")
    w(f"M117 {name} done")
    with open(out_path, "w") as fh:
        fh.write("\n".join(out) + "\n")
    print(f"Wrote {out_path}: flow test at {a.temp} C; bands {', '.join(f'{q:g}' for q in qs)} mm^3/s "
          f"(speeds {', '.join(f'{q / mm3_per_mm:.0f}' for q in qs)} mm/s); {z + 0.0:.1f} mm tall; "
          f"~{t / 60:.0f} min of moves (plus heating), {e_total / 1000:.2f} m filament")


if __name__ == "__main__":
    main()
