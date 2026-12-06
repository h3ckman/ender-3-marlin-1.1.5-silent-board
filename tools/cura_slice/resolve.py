"""Resolve a Cura 5 settings stack (Creality Ender-3 Pro, 0.4 nozzle, generic PLA) to flat values.

Rebuilds what Cura's frontend does before it calls CuraEngine: profile (quality_changes) >
Creality quality > material > variant > your machine settings > printer definitions >
fdmprinter defaults, with the "=formula" values evaluated. Used by slice.py.
Paths: Cura 5.13 app in /Applications, its config in ~/Library/Application Support/cura/5.13.
"""
import json, math, re, sys, os, configparser
R = "/Applications/UltiMaker Cura.app/Contents/Resources/share/cura/resources"
C = os.path.expanduser("~/Library/Application Support/cura/5.13")

def load_def(name, d="definitions"):
    p = f"{R}/{d}/{name}.def.json"
    if not os.path.exists(p): p = f"{R}/definitions/{name}.def.json"
    return json.load(open(p))

def flatten(node, out):
    for k, v in node.items():
        out[k] = v
        if "children" in v: flatten(v["children"], out)

# fdmprinter tree
fdm = load_def("fdmprinter"); META = {}
for cat in fdm["settings"].values():
    flatten(cat.get("children", {}), META)
ext_def = load_def("fdmextruder", "definitions")
EXT_META = {}
for cat in ext_def["settings"].values(): flatten(cat.get("children", {}), EXT_META)
META.update({k: v for k, v in EXT_META.items() if k not in META})

def def_chain(name, d):
    chain = []
    while name:
        j = load_def(name, d); chain.append(j); name = j.get("inherits")
    return chain  # most specific first

def def_layer(chain):
    """values from definition overrides (most specific wins) then base defaults"""
    layer = {}
    for j in reversed(chain):
        for k, v in j.get("overrides", {}).items():
            if "value" in v: layer[k] = ("=" + v["value"]) if isinstance(v["value"], str) else v["value"]
            elif "default_value" in v: layer[k] = v["default_value"]
    return layer

def ini_values(path):
    cp = configparser.ConfigParser(interpolation=None, strict=False); cp.optionxform = str
    cp.read(path)
    return dict(cp["values"]) if cp.has_section("values") else {}

def conv(k, v):
    """config file string -> python value or formula"""
    if isinstance(v, str):
        if v.startswith("="): return v
        t = META.get(k, {}).get("type")
        try:
            if t == "float": return float(v)
            if t in ("int",): return int(float(v))
            if t == "bool": return v.strip() in ("True", "true", "1")
            if t in ("[int]",): return v
        except ValueError:
            return "=" + v
    return v

base_defaults = {}
for k, m in META.items():
    if "value" in m: base_defaults[k] = ("=" + m["value"]) if isinstance(m["value"], str) else m["value"]
    elif "default_value" in m: base_defaults[k] = m["default_value"]

def build(global_layers, ext_layers):
    """layers: list of dicts, highest priority first. Returns resolved global and extruder dicts."""
    gl = [{k: conv(k, v) for k, v in L.items()} for L in global_layers] + [base_defaults]
    el = [{k: conv(k, v) for k, v in L.items()} for L in ext_layers]
    cache_g, cache_e = {}, {}

    def raw(k, stack):
        for L in stack:
            if k in L: return L[k]
        return None

    def get(k, ctx):
        per_ext = META.get(k, {}).get("settable_per_extruder", True)
        if ctx == "e" and not per_ext and k not in EXT_META: ctx = "g"
        cache = cache_e if ctx == "e" else cache_g
        if k in cache: return cache[k]
        stack = (el + gl) if ctx == "e" else gl
        v = raw(k, stack)
        if isinstance(v, str) and v.startswith("="):
            v = evaluate(v[1:], ctx, k)
        cache[k] = v
        return v

    def evaluate(expr, ctx, key):
        g = {}
        try:
            g.update({"math": math, "__builtins__": __builtins__, "resolveOrValue": lambda k: get(k, "g"),
                               "extruderValue": lambda i, k: get(k, "e"), "extruderValues": lambda k: [get(k, "e")],
                               "defaultExtruderPosition": lambda: "0", "anyExtruderWithMaterial": lambda k: "0",
                               "anyExtruderNrWithOrDefault": lambda k: "0", "valueFromContainer": lambda *a: None,
                               "extruder_nr": 0})
            return eval(expr, GlobalNS(g, ctx))
        except Exception as ex:
            errs.append((key, expr[:60], repr(ex)[:80])); return META.get(key, {}).get("default_value")

    class GlobalNS(dict):
        """globals for eval: setting names resolve lazily (works inside comprehensions too)"""
        def __init__(self, base, ctx): super().__init__(base); self.ctx = ctx
        def __missing__(self, k):
            if k in META or k in EXT_META: return get(k, self.ctx)
            raise KeyError(k)

    errs = []
    G = {k: get(k, "g") for k in META}
    E = {k: get(k, "e") for k in META if META[k].get("settable_per_extruder", True) or k in EXT_META}
    return G, E, errs

def stacks(qc_global, qc_ext, quality):
    machine = def_layer(def_chain("creality_ender3pro", "definitions"))
    ext_machine = def_layer(def_chain("creality_base_extruder_0", "extruders"))
    dc = ini_values(f"{C}/definition_changes/Creality+Ender-3+Pro_settings.inst.cfg")
    q_g = ini_values(f"{R}/quality/creality/base/base_global_{quality}.inst.cfg")
    q_e = ini_values(f"{R}/quality/creality/base/base_0.4_PLA_{quality}.inst.cfg")
    material = {"material_print_temperature": 200, "material_standby_temperature": 175, "material_bed_temperature": 60,
                "cool_fan_speed": 100, "material_diameter": 1.75, "material_type": "PLA"}
    variant = {"machine_nozzle_size": 0.4}
    gl = [qc_global, q_g, machine | dc]
    el = [qc_ext, q_e, material, variant, ext_machine]
    return build(gl, el)
