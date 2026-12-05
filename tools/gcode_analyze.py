#!/usr/bin/env python3
"""Estimate how hard a G-code file pushes this printer's 8-bit firmware.

Usage: python3 tools/gcode_analyze.py FILE.gcode [FILE2.gcode ...]

For every move it works out length, commanded speed and motor steps, then reports:
- moves per second the firmware must plan, over time (in 0.25 s windows of
  nominal print time), compared with the limits that matter on this build:
  50/s is where DEFAULT_MINSEGMENTTIME (20 ms) starts stretching moves when the
  planner queue is less than half full;
- moves too small for the planner (fewer than MIN_STEPS_PER_SEGMENT = 6 steps on
  every axis), which Marlin skips and folds into the next move;
- the same per feature type (outer wall, inner wall, skin, ...), since outer-wall
  hiccups are the ones that show as zits;
- retraction counts.

"Nominal" time assumes each move runs at its commanded feed rate. Acceleration
(500 mm/s^2) makes real moves slower, so real demand is at most the nominal figure.
"""
import math
import sys
from collections import defaultdict

STEPS = {"X": 80.0, "Y": 80.0, "Z": 400.0, "E": 97.40}
MAX_FEED = {"X": 500.0, "Y": 500.0, "Z": 5.0, "E": 50.0}   # mm/s
MIN_STEPS_PER_SEGMENT = 6
WINDOW = 0.25  # s
THRESHOLDS = (50, 100, 150, 200, 300, 400)


def pct(sorted_vals, p):
    if not sorted_vals:
        return 0.0
    return sorted_vals[min(len(sorted_vals) - 1, int(p / 100 * len(sorted_vals)))]


def analyze(path):
    pos = {"X": 0.0, "Y": 0.0, "Z": 0.0, "E": 0.0}
    abs_xyz, abs_e = True, True
    feed = 1500.0 / 60
    ftype = "START"
    t = 0.0
    windows = defaultdict(int)          # window index -> extrusion moves planned
    win_bytes = defaultdict(int)
    print_time = 0.0
    per_type = defaultdict(lambda: {"n": 0, "lens": [], "rates": [], "tiny": 0, "time": 0.0})
    tiny_total = moves_total = retracts = 0
    lines = 0

    with open(path, "rb") as fh:
        for raw in fh:
            lines += 1
            line = raw.split(b";", 1)[0].strip().decode("ascii", "replace")
            if not line:
                s = raw.decode("ascii", "replace")
                if s.startswith(";TYPE:"):
                    ftype = s[6:].strip()
                continue
            words = line.split()
            cmd = words[0].upper()
            args = {}
            for w in words[1:]:
                try:
                    args[w[0].upper()] = float(w[1:])
                except ValueError:
                    pass
            if cmd == "G90": abs_xyz = abs_e = True; continue
            if cmd == "G91": abs_xyz = abs_e = False; continue
            if cmd == "M82": abs_e = True; continue
            if cmd == "M83": abs_e = False; continue
            if cmd == "G92":
                for a in "XYZE":
                    if a in args: pos[a] = args[a]
                continue
            if cmd not in ("G0", "G1"):
                continue
            if "F" in args:
                feed = args["F"] / 60
            d = {}
            for a in "XYZE":
                if a in args:
                    absolute = abs_e if a == "E" else abs_xyz
                    tgt = args[a] if absolute else pos[a] + args[a]
                    d[a] = tgt - pos[a]
                    pos[a] = tgt
                else:
                    d[a] = 0.0
            xyz = math.sqrt(d["X"] ** 2 + d["Y"] ** 2 + d["Z"] ** 2)
            length = xyz if xyz > 0 else abs(d["E"])
            if length == 0:
                continue
            speed = feed
            for a in "XYZE":
                if d[a]:
                    speed = min(speed, MAX_FEED[a] * length / abs(d[a]))
            dt = length / speed
            moves_total += 1
            steps = max(abs(d[a]) * STEPS[a] for a in "XYZE")
            extruding = d["E"] > 0 and xyz > 0
            if d["E"] < 0 and xyz == 0:
                retracts += 1
            if steps < MIN_STEPS_PER_SEGMENT:
                tiny_total += 1
                if extruding:
                    per_type[ftype]["tiny"] += 1
            if extruding:
                pt = per_type[ftype]
                pt["n"] += 1
                pt["lens"].append(xyz)
                pt["rates"].append(1 / dt)
                pt["time"] += dt
                print_time += dt
                windows[int(t / WINDOW)] += 1
            win_bytes[int(t / WINDOW)] += len(raw)
            t += dt

    # Demand: fraction of extrusion windows (weighted by time) above each threshold
    rates = sorted(n / WINDOW for n in windows.values())
    busy = len(rates)
    print(f"\n=== {path.rsplit('/', 1)[-1]}")
    print(f"lines {lines:,} | moves {moves_total:,} | retractions {retracts:,} | "
          f"nominal time {t/60:.1f} min (extruding {print_time/60:.1f} min)")
    print(f"moves skipped by planner (<{MIN_STEPS_PER_SEGMENT} steps): {tiny_total:,} "
          f"({100*tiny_total/max(1,moves_total):.1f}%)")
    print(f"extrusion demand, moves/s over {WINDOW}s windows: "
          f"median {pct(rates,50):.0f}, p90 {pct(rates,90):.0f}, p99 {pct(rates,99):.0f}, max {rates[-1] if rates else 0:.0f}")
    print("share of extruding time above:", "  ".join(
        f">{th}/s {100*sum(r > th for r in rates)/max(1,busy):.1f}%" for th in THRESHOLDS))
    peak_bytes = max(win_bytes.values()) / WINDOW if win_bytes else 0
    print(f"peak SD read demand: {peak_bytes/1024:.1f} KB/s")
    print(f"{'feature':<14}{'moves':>8}{'min':>7}{'len p10':>9}{'len med':>9}{'rate med':>10}{'rate p90':>10}{'<6 steps':>10}")
    for name, pt in sorted(per_type.items(), key=lambda kv: -kv[1]["time"]):
        lens, rts = sorted(pt["lens"]), sorted(pt["rates"])
        print(f"{name:<14}{pt['n']:>8,}{pt['time']/60:>7.1f}{pct(lens,10):>8.3f}m{pct(lens,50):>8.3f}m"
              f"{pct(rts,50):>9.0f}/s{pct(rts,90):>9.0f}/s{pt['tiny']:>10,}")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        sys.exit(__doc__)
    for p in sys.argv[1:]:
        analyze(p)
