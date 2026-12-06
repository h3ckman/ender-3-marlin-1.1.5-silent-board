#!/usr/bin/env python3
"""Slice an STL with Cura's own engine, outside Cura, with one of our profiles.

Usage:
  python3 tools/cura_slice/slice.py PROFILE_DIR MODEL.stl OUT.gcode [--scale 1.25]
  python3 tools/cura_slice/slice.py --from-gcode SLICED.gcode MODEL.stl OUT.gcode [--scale 1.25]

PROFILE_DIR is a cura/profile_* folder. --from-gcode reuses the settings Cura embedded at the
end of a G-code file, to check that this reproduces Cura (the Upper_W letter at 125 % came out
with the same path lengths, layer count and time as Cura's own slice: 4 h 04).
The model is centred on the bed. Start and end G-code are stubs (G28 / M84): this is for
comparing time, filament and retractions, not for printing. Print from Cura.
"""
import argparse, configparser, json, os, re, struct, subprocess, sys, tempfile
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import resolve as RS

ENGINE = "/Applications/UltiMaker Cura.app/Contents/Resources/CuraEngine"


def ini(text):
    cp = configparser.ConfigParser(interpolation=None, strict=False)
    cp.optionxform = str
    cp.read_string(text.replace("\\n", "\n"))
    return dict(cp["values"]), cp["metadata"].get("quality_type")


def scaled_stl(src, s, dst):
    b = open(src, "rb").read()
    if b[:5] == b"solid" and b"facet" in b[:400]:
        t = b.decode(errors="ignore")
        t = re.sub(r"vertex\s+(\S+)\s+(\S+)\s+(\S+)",
                   lambda m: "vertex %.6f %.6f %.6f" % tuple(float(x) * s for x in m.groups()), t)
        open(dst, "w").write(t)
        return
    n = struct.unpack("<I", b[80:84])[0]
    out = bytearray(b[:84])
    for i in range(n):
        o = 84 + i * 50
        v = struct.unpack("<12f", b[o:o + 48])
        out += struct.pack("<12f", *(v[:3] + tuple(x * s for x in v[3:]))) + b[o + 48:o + 50]
    open(dst, "wb").write(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("source", help="profile folder, or a G-code file with --from-gcode")
    ap.add_argument("stl")
    ap.add_argument("out")
    ap.add_argument("--from-gcode", action="store_true")
    ap.add_argument("--scale", type=float, default=1.0)
    a = ap.parse_args()
    if a.from_gcode:
        blob = "".join(l[11:].rstrip("\n") for l in open(a.source, errors="ignore") if l.startswith(";SETTING_3 "))
        j = json.loads(blob)
        qg, qt = ini(j["global_quality"])
        qe, _ = ini(j["extruder_quality"][0])
    else:
        fs = sorted(os.listdir(a.source))
        g = [f for f in fs if f.startswith("creality_ender3pro")][0]
        e = [f for f in fs if "extruder" in f][0]
        qg, qt = ini(open(os.path.join(a.source, g)).read())
        qe, _ = ini(open(os.path.join(a.source, e)).read())
    G, E, errs = RS.stacks(qg, qe, qt)
    for x in errs[:10]:
        print("formula failed (default used):", x, file=sys.stderr)

    def fmt(v):
        if isinstance(v, bool): return "true" if v else "false"
        if isinstance(v, (list, dict)): return json.dumps(v)
        return str(v)

    skip = {"machine_start_gcode", "machine_end_gcode"}
    args = [ENGINE, "slice", "-p"]
    for k, v in G.items():
        if v is not None and k not in skip: args += ["-s", f"{k}={fmt(v)}"]
    args += ["-s", "machine_start_gcode=G28", "-s", "machine_end_gcode=M84", "-e0"]
    for k, v in E.items():
        if v is not None and k not in skip: args += ["-s", f"{k}={fmt(v)}"]
    stl = a.stl
    tmp = None
    if a.scale != 1.0:
        tmp = tempfile.NamedTemporaryFile(suffix=".stl", delete=False).name
        scaled_stl(a.stl, a.scale, tmp)
        stl = tmp
    args += ["-l", stl, "-s", "center_object=true", "-o", a.out]
    r = subprocess.run(args, capture_output=True, text=True)
    if tmp: os.unlink(tmp)
    if r.returncode:
        print(r.stderr[-2000:], file=sys.stderr)
        sys.exit(r.returncode)
    print(f"{a.out}: quality {qt}, layer {G['layer_height']} mm, infill {E['infill_sparse_density']:g} %, "
          f"{E['wall_line_count']} walls ({len(errs)} formulas fell back to defaults)")


if __name__ == "__main__":
    main()
