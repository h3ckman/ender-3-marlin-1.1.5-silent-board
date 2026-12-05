from lcd import LCD, DEG
from big import big, big_width
def header(l, left, right=""):
    l.box(0, 0, 128, 9)
    l.text(2, 7, left, v=0)
    if right: l.rtext(126, 7, right, v=0)

def printing():
    l = LCD()
    header(l, "GROTE-PLAQUE-6", "62%")
    l.bar(0, 11, 128, 7, 0.62)
    x = big(l, 2, 22, "0:31"); l.text(x+3, 34, "left")
    l.rtext(126, 27, "LAYER 18/32"); l.rtext(126, 35, "Z 2.28")
    l.hline(0, 39, 128, dotted=True)
    l.text(2, 49, "\x08210" + DEG); l.text(44, 49, "BED 65" + DEG)
    l.text(2, 60, "took 0:52 of ~1:23")
    return l

def printing_alert():
    l = LCD()
    header(l, "GROTE-PLAQUE-6", "62%")
    l.bar(0, 11, 128, 7, 0.62)
    x = big(l, 2, 22, "0:31"); l.text(x+3, 34, "left")
    l.rtext(126, 27, "LAYER 18/32"); l.rtext(126, 35, "Z 2.28")
    l.hline(0, 39, 128, dotted=True)
    l.text(2, 49, "\x08203" + DEG + ">210"); l.text(70, 49, "BED 65" + DEG)
    l.box(0, 53, 128, 11); l.text(2, 61, "speed 120%  2 stalls", v=0)
    return l

def idle():
    l = LCD()
    header(l, "ENDER-3 PRO", "READY")
    l.text(4, 18, "NOZZLE"); l.text(70, 18, "BED")
    big(l, 4, 21, "24\x09"); big(l, 70, 21, "23\x09")
    l.text(4, 44, "off"); l.text(70, 44, "off")
    l.hline(0, 47, 128, dotted=True)
    l.text(2, 55, "Last GROTE-PLAQUE-6")
    l.text(2, 63, "OK 1:23  no stalls")
    return l

def heating():
    l = LCD()
    header(l, "HEATING PLA", "~1:40")
    l.text(2, 18, "NOZZLE"); l.rtext(126, 18, "to 210" + DEG)
    big(l, 2, 21, "148\x09"); l.bar(48, 24, 80, 7, 148/210)
    l.text(2, 45, "BED"); l.rtext(126, 45, "63" + DEG + " to 65" + DEG)
    l.bar(0, 48, 128, 6, 63/65)
    l.text(2, 63, "next GROTE-PLAQUE-6")
    return l

def done():
    l = LCD()
    header(l, "DONE", "1:23:07")
    l.text(2, 18, "GROTE-PLAQUE-6")
    l.text(2, 28, "32 layers   0.71 m")
    l.text(2, 37, "Cura said 0:42 (x2.0)")
    l.text(2, 46, "no stalls  cpu 610/s")
    l.hline(0, 49, 128, dotted=True)
    l.text(2, 60, "click: print again")
    return l

def about(title, lines):
    l = LCD()
    header(l, title)
    for i, t in enumerate(lines): l.text(2, 18 + i*9, t)
    return l

def confirm():
    l = LCD()
    header(l, "PRINT?")
    l.text(2, 18, "GROTE-PLAQUE-6")
    l.text(2, 28, "Cura 0:42  real ~1:24")
    l.text(2, 37, "0.71 m    32 layers")
    l.text(2, 46, "68x42x4 mm  0.12 mm")
    l.box(8, 51, 50, 12); l.ctext(33, 60, "PRINT", v=0)
    l.frame(70, 51, 50, 12); l.ctext(95, 60, "cancel")
    return l

def menu(rows, sel):
    l = LCD()
    for i, (t, right) in enumerate(rows):
        base = 8 + i*10
        if i == sel: l.box(0, base-8, 122, 10)
        v = 0 if i == sel else 1
        l.text(2, base, t, v=v)
        if right: l.rtext(120, base, right, v=v)
    l.box(125, 0, 3, 24)   # scrollbar
    return l

SCREENS = {
 "1-printing": printing(),
 "2-printing-alert": printing_alert(),
 "3-idle": idle(),
 "4-heating": heating(),
 "5-done": done(),
 "6-confirm-print": confirm(),
 "7-main-menu": menu([("Print from SD", ">"), ("Print again", ""), ("Preheat PLA 210/65", ""), ("Filament", ">"), ("Level corners", ""), ("Move / Home", ">")], 0),
 "8-maintenance-menu": menu([("< Maintenance", ""), ("Park for nozzle swap", ""), ("Autotune nozzle PID", ""), ("Autotune bed PID", ""), ("E-steps 100 mm test", ""), ("Motors off", "")], 1),
 "9-about-firmware": about("ABOUT  FIRMWARE", ["Marlin 2.1.3 h3ckman", "build d1141fe Dec 05", "LinAdv K0.60 BedPID", "EEPROM V91 ok", "last: Stv0 Cap610/s"]),
 "10-about-hardware": about("ABOUT  HARDWARE", ["V1.1.5 Silent board", "ATmega1284P  16 MHz", "Optiboot  115200 baud", "TMC2208 standalone x4", "E 97.40 XY 80 Z 400"]),
 "11-about-health": about("ABOUT  HEALTH", ["Up 3:12  reset: power", "RAM free 10.9 KB", "Flash 120.1 / 127 KB", "USB host: active 2s", "Bed PWM 34%  H 41%"]),
 "12-about-calibration": about("ABOUT  CALIBRATION", ["E 97.40  K 0.60", "PID H 29.8 1.96 55.5", "PID B 462 85.5 625", "Babystep Z +0.04", "Accel 500  JD 0.08"]),
}
for name, l in SCREENS.items(): l.png(f"{name}.png", scale=4)
print("rendered", len(SCREENS))
