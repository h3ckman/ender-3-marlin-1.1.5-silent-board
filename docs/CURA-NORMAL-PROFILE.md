# "Normal" Cura profile

**Goal (2026-12-06):** a second Cura profile for everyday parts on the same printer (Ender 3 Pro, all-metal hotend, Bowden, 0.4 mm nozzle, PLA at about 200 °C). It should balance detail, filament and print time better than the minis profile, which makes larger parts take far too long. The minis profile (v5) stays as it is for minis.

**Status:** Normal v2 is current (`cura/Alex Normal v2 0.2mm Ender 3 Pro.curaprofile`, text in `cura/profile_normal_v2/`). It is v1 with the retraction cap raised from 10 to 15. v1 printed a Spider-Man bust with no flaws (2026-12-07). The flow test (`calibration/flow-test-200C.gcode`, `-210C`) is not printed yet.

## Normal v2 (2026-12-07): retraction cap 15

The only change from v1 is `retraction_count_max` 10 → 15. The cap barely kicked in on the ball peg print: at most 9 retractions on any 5 mm of filament, and only 2 spots that full. On a stress model (5 × 5 grid of 4 mm pins, 12 mm tall) v2 retracts on 1,504 travels instead of 1,266, so fewer strings between islands, for about 2 extra minutes. The worst pile-up stays at 6 retractions per 5 mm of filament; the Crusader jammed at 65. The W letter doesn't change (19 retractions either way).

## Flow: Cura and the printer multiply

There are two flow settings, and they stack:

- **Cura's Flow** (`material_flow`, 95 in the profile) is baked into the E numbers of the G-code. The file has no flow command.
- **The printer's Flow** (Tune → Flow, or `M221`) multiplies on top of that while printing. It isn't saved to EEPROM and goes back to 100 % at power on. The status screen shows "flow N%" only when it isn't 100.

So Cura 92 % with the printer at 96 % extrudes 0.92 × 0.96 = **88 %**. Keep the printer at 100 % and set flow in Cura only.

## Starting point: Upper_W and Upper_L

Both were sliced with Minis v5 at 0.2 mm layers and 8 % infill, and both printed perfectly. The W is Fredoka `Upper_W.stl` at 125 % (100 × 76 × 25 mm).

| | Upper_W | Upper_L |
|---|---|---|
| Cura time | 4 h 04 | 5 h 16 |
| Filament | 11.8 m | 15.2 m |

Almost everything ran at mini speeds. Infill took about 42 % of the time, inner walls about 24 %, outer wall and skin about 14 % each. The fastest feature (infill) only asked the hotend for 3.8 mm³/s.

## What limits speed on this printer

1. **Acceleration: 500 mm/s² for X and Y** in the firmware (`DEFAULT_MAX_ACCELERATION {500, 500, 100, 5000}`). Cura's printer definition uses the same 500 in its time estimate. Gyroid infill and small features are mostly short moves that never reach their set speed, so this matters more than the speed settings (see the results below).
2. **How fast the hotend can melt PLA (max volumetric flow).** Unmeasured; the flow test measures it. Normal v1 asks for at most 6.8 mm³/s, which a stock-size heater on an all-metal hotend normally manages. The flow test confirms that it's below 80 % of what this hotend can do.
3. **CPU per move:** about 325 moves/s measured by the planner stats. Not a limit for normal parts; the Done screen's stall count would show it.
4. **No Linear Advance** (compiled out), so the outer wall stays at 35 mm/s to keep corners sharp.

## Normal v1 settings

Retraction stays as in v5 for heat creep safety: distance 5 mm (change it to the retraction test's winner), cap 10. Kept from v5: flow 95 %, 200 °C (205 first layer), bed 65, monotonic top, tree supports, first layer 20 mm/s with −0.1 mm elephant-foot compensation.

| Area | Minis v5 | Normal v1 | Why |
|---|---|---|---|
| Layer height | 0.12 | **0.2** | Upper_W/L show 0.2 looks good on this printer |
| Line width | 0.4 (outer 0.38) | **0.42**, outer 0.4, infill 0.45 | Slightly fewer lines; outer wall stays sharp |
| Walls | 3 | **3** | Strong enough for parts |
| Top / bottom | 0.84 / 0.6 | **0.8 / 0.6** | 4 / 3 layers |
| Infill | gyroid 8 % | **gyroid 12 %** | Safer default for parts; use 8 % for decorative pieces |
| Infill layer thickness | 0.12 | **0.4** (infill every other layer) | Worth 43 min on the W (see below) |
| Speeds: outer / inner / infill / top-bottom / top surface | 25 / 35 / 50 / 25 / 20 | **35 / 60 / 40 / 45 / 35** | Infill 40 mm/s at double height = 6.8 mm³/s |
| Acceleration print / outer / travel | 500 / 400 / 1000 | **500 / 500 / 500** | What the firmware actually does, so Cura's estimate stays honest |
| Minimum layer time | 12 s | **8 s** | |
| Combing | Within infill, max 10 mm | **Not on Outer Surface**, no limit | 679 → 19 retractions on the W |
| Retract before outer wall | forced | **automatic** (Cura default) | That was a mini zit fix |
| Z seam | Back | **Sharpest corner, Smart hiding** | Hides the seam in corners on parts |
| Skirt | 3 lines | **2 lines** | |
| Optimize wall order | off | **on** | Less travel |

## Results on paper (Upper_W at 125 %)

Sliced with Cura's own engine through `tools/cura_slice/`, which rebuilds Cura's settings stack. Run with the settings embedded in your v5 file, it reproduces Cura's slice: 4 h 04, the same layer count, and path lengths within 0.3 %. Times are Cura's estimates; earlier prints finished within a few minutes of them.

| Slice | Time | Filament | Retractions | Notes |
|---|---|---|---|---|
| Minis v5, 0.2 mm, 8 % (as printed) | 4 h 04 | 11.8 m | 679 | |
| **Normal v1** (12 %) | **2 h 29** | 13.2 m | **19** | −39 % time |
| Normal v1 at 8 % infill | 2 h 16 | 11.7 m | 19 | Same filament as the v5 print |
| Normal v1 with 2 walls | 2 h 13 | 11.6 m | 18 | Decorative only |
| Normal v1, infill 55 mm/s | 2 h 26 | 13.2 m | 19 | Only 3 min: acceleration-limited; needs ≥ 9.4 mm³/s |
| Normal v1, acceleration 1000 / travel 1500 | 2 h 20 | 13.2 m | 19 | Needs `M201 X1000 Y1000`; −9 min |
| Both of the above | 2 h 16 | 13.2 m | 19 | |
| Normal v1 with infill every layer (at 80 mm/s) | 3 h 12 | 13.4 m | 19 | Combined infill is the biggest single win |
| 0.28 mm draft variant | 1 h 58 | 13.2 m | 18 | Coarser layers |

**Takeaways:**
- Normal v1 is about **40 % faster** with **97 % fewer retractions**, so less heat creep risk too.
- With 12 % infill it uses 12 % more filament than the 8 % letter print; at 8 % it uses the same.
- Faster infill and higher acceleration together save only 13 more minutes, so neither is worth chasing now.
- Infill % and the wall count are the real knobs for big parts.

## Steps

0. ✅ Plan.
1. ✅ Flow test generator: `python3 tools/tower_test.py flow --temp 200`. It's a 90 mm one-wall cylinder printed as a spiral (no seam, no retractions), with eight 4 mm bands at 4, 6 … 18 mm³/s (28–126 mm/s at 0.3 × 0.5 mm). About 10 minutes plus heating.
2. ✅ Normal v1 profile.
3. ✅ Checked on paper (table above).
4. **You:** print the flow test at 200 °C.
   - Go up the wall to the first band that looks worse than the ones below it: thin or see-through lines, rough or matte, gaps between layers, or extruder clicks. The LCD shows the band number while printing.
   - **If bands 1–3 (up to 8 mm³/s) are clean**, Normal v1 is safe as is.
   - If band 3 is already bad, print the 210 °C version and raise the profile temperature, or I'll lower the infill speed.
5. ✅ (Spider-Man bust on v1, no flaws.) **You:** import Normal v2 and print a 20 mm calibration cube (dimensions within ±0.1 mm, corners, top surface), then a real part. Afterwards, read the Done screen: real time against Cura's, and no stalls.
6. Optional, low value: `M201 X1000 Y1000` in the start G-code for −9 min on the W. Ghosting needs a ringing test first.
7. Optional: an official 0.28 draft profile (1 h 58 on the W) for jigs and prototypes.

To check a profile change on paper:

```bash
python3 tools/cura_slice/slice.py cura/profile_normal_v2 MODEL.stl /tmp/out.gcode --scale 1.25
python3 tools/cura_slice/compare.py OLD.gcode /tmp/out.gcode
```

Firmware: nothing to change. The firmware work stays paused.
