"""Round-2 look-and-feel mockups: real icons (icons.py), real fonts. Writes lf-*.png and lcd-mockups-v2.png."""
import math
from lcd import LCD, DEG
from big import big
from icons import ICONS, WARN_BIG

def icon(l, x, top, name, v=1):
    for r, row in enumerate(ICONS[name]):
        for c, ch in enumerate(row):
            if ch == "#": l.set(x + c, top + r, v)

def header(l, left, right=""):
    l.box(0, 0, 128, 9); l.text(2, 7, left, v=0)
    if right: l.rtext(126, 7, right, v=0)

def spark(l, x, y, w, h, vals, lo, hi, target=None):
    """Sparkline: newest value at the right; dotted target line."""
    if target is not None:
        ty = y + h - 1 - round((target - lo) * (h - 1) / (hi - lo))
        for i in range(x, x + w, 2): l.set(i, ty)
    prev = None
    for i, v in enumerate(vals[-w:]):
        vy = y + h - 1 - round((min(max(v, lo), hi) - lo) * (h - 1) / (hi - lo))
        if prev is not None:
            for yy in range(min(prev, vy), max(prev, vy) + 1): l.set(x + i, yy)
        else: l.set(x + i, vy)
        prev = vy

heat_curve = [25 + (210 - 25) * (1 - math.exp(-t / 22)) for t in range(0, 60)]
heat_curve = [min(v, 148) if t > 30 else v for t, v in enumerate(heat_curve)]
heat_curve = [25 + (148 - 25) * min(1, t / 52) ** 0.8 for t in range(60)]
steady = [210 + 0.6 * math.sin(t / 3) - (3.5 * math.exp(-(t - 38) / 4) if t >= 38 else 0) for t in range(60)]
tune = [210 + 6 * math.sin(t / 4.2) * (1 if t > 6 else t / 6) for t in range(60)]

def splash():
    l = LCD()
    l.text(28, 14, "ENDER-3 PRO", sc=1)
    x = 20; x = big(l, x, 20, "2")
    l.box(x - 1, 31, 2, 2); x = big(l, x + 3, 20, "1")
    l.box(x - 1, 31, 2, 2); big(l, x + 3, 20, "3")
    l.text(70, 33, "h3ckman")
    l.hline(0, 40, 128, dotted=True)
    l.ctext(64, 51, "build 97a9f43")
    l.ctext(64, 61, "V1.1.5  1284P")
    return l

def idle():
    l = LCD()
    header(l, "ENDER-3 PRO", "READY")
    icon(l, 4, 12, "nozzle"); icon(l, 70, 12, "bed")
    big(l, 4, 23, "24\x09"); big(l, 70, 23, "23\x09")
    l.text(16, 19, "off"); l.text(82, 19, "off")
    l.hline(0, 40, 128, dotted=True)
    icon(l, 2, 44, "layers"); l.text(13, 51, "grotes-plaque-6")
    icon(l, 2, 54, "clock"); l.text(13, 61, "1:23  OK  no stalls")
    return l

def heating():
    l = LCD()
    header(l, "HEATING", "ready 1m40s")
    icon(l, 2, 12, "nozzle"); l.rtext(126, 19, "to 210" + DEG)
    big(l, 2, 22, "148\x09")
    spark(l, 50, 22, 76, 13, heat_curve, 20, 215, target=210)
    icon(l, 2, 41, "bed"); l.text(13, 48, "63" + DEG); l.rtext(126, 48, "to 65" + DEG)
    l.bar(40, 42, 50, 6, 63 / 65)
    l.text(2, 62, "next grotes-plaque-6")
    return l

def printing():
    l = LCD()
    header(l, "grotes-plaque-6", "62%")
    l.bar(0, 11, 128, 7, 0.62)
    x = big(l, 2, 22, "0:31"); l.text(x + 3, 34, "left")
    icon(l, 84, 21, "layers"); l.rtext(126, 28, "18/32")
    icon(l, 84, 30, "z"); l.rtext(126, 37, "2.28")
    l.hline(0, 40, 128, dotted=True)
    icon(l, 2, 43, "nozzle"); l.text(12, 50, "210" + DEG)
    icon(l, 2, 53, "bed"); l.text(12, 60, "65" + DEG)
    spark(l, 44, 43, 50, 9, steady, 200, 214, target=210)
    icon(l, 98, 43, "fan"); l.rtext(126, 50, "100")
    icon(l, 44, 54, "clock"); l.text(54, 61, "0:52 / ~1:23")
    return l

def printing_layer1():
    l = printing()
    l.box(0, 52, 128, 12, 0)
    l.box(0, 53, 128, 11); icon(l, 2, 54, "z", v=0); l.text(13, 61, "knob sets Z", v=0); l.rtext(126, 61, "+0.04", v=0)
    return l

def printing_alert():
    l = printing()
    l.box(0, 52, 128, 12, 0)
    l.box(0, 53, 128, 11); icon(l, 2, 54, "warn", v=0)
    l.text(13, 61, "speed 120% 2 stalls", v=0)
    return l

def done():
    l = LCD()
    header(l, "DONE", "1:23:07")
    l.text(2, 18, "grotes-plaque-6")
    icon(l, 2, 21, "layers"); l.text(12, 28, "32  0.71 m")
    icon(l, 2, 30, "clock"); l.text(12, 37, "Cura 0:42 real 1:23")
    l.hline(0, 40, 128, dotted=True)
    icon(l, 2, 43, "bed"); l.text(12, 50, "49" + DEG + " safe in ~3 min")
    l.bar(0, 53, 128, 5, 0.55)
    l.text(2, 63, "no stalls  cpu 610/s")
    return l

def error():
    l = LCD()
    l.box(0, 0, 128, 9); l.text(2, 7, "HALTED", v=0); l.rtext(126, 7, "click=mute", v=0)
    for r, row in enumerate(WARN_BIG):
        for c, ch in enumerate(row):
            if ch == "#": l.set(2 + c, 12 + r)
    l.text(22, 19, "Nozzle won't heat")
    l.text(22, 28, "(Heating failed)")
    l.hline(0, 32, 128, dotted=True)
    l.text(2, 42, "Check heater and")
    l.text(2, 51, "thermistor wiring,")
    l.text(2, 60, "then power-cycle.")
    return l

def autotune():
    l = LCD()
    header(l, "AUTOTUNE NOZZLE", "3/8")
    l.bar(0, 11, 128, 6, 3 / 8)
    icon(l, 2, 21, "nozzle"); big(l, 12, 21, "213\x09")
    spark(l, 54, 20, 72, 16, tune, 200, 220, target=210)
    l.hline(0, 40, 128, dotted=True)
    l.text(2, 50, "Cycle 3 of 8 at 210" + DEG)
    l.text(2, 60, "~6 min, saves at end")
    return l

def icon_sheet():
    l = LCD()
    header(l, "ICONS (real size)")
    for i, n in enumerate(ICONS):
        x = 4 + (i % 4) * 30; y = 14 + (i // 4) * 22
        icon(l, x, y, n); l.text(x + 10, y + 7, n[:3])
    for r, row in enumerate(WARN_BIG):
        for c, ch in enumerate(row):
            if ch == "#": l.set(100 + c, 38 + r)
    return l

SCREENS = {
    "1-splash": splash(), "2-idle": idle(), "3-heating": heating(), "4-printing": printing(),
    "5-printing-layer-1": printing_layer1(), "6-printing-alert": printing_alert(), "7-done-cooling": done(),
    "8-error": error(), "9-autotune": autotune(), "10-icons": icon_sheet(),
}
if __name__ == "__main__":
    for n, l in SCREENS.items(): l.png(f"lf-{n}.png", scale=4)
    print("rendered", len(SCREENS))
