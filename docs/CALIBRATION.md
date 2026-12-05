# Calibrating for minis: zits and strings

**Why (2026-12-05):** the Paladin Crusader (v3 profile, flow 100 %) came out covered in zits, with fine strings over the base. The firmware wasn't the cause: the Done screen showed **no stalls**, cpu 325 moves/s, and real time 2:00 against Cura's 2:05. Zits from the firmware happen when the motion queue runs dry and the nozzle pauses mid-wall; the planner stats rule that out.

**What it is:** plastic oozing from the nozzle. A mini has several separate parts on many layers (sword, head, shield, arms), so every layer has several retract, travel and restart cycles. Whatever oozes during them lands on the surface. The grotes plaque, one continuous outline per layer, printed without zits on nearly the same settings. Slow outer walls (20 mm/s) and the 12 s minimum layer time give a hot nozzle more time to ooze.

## Order

Change one thing at a time, on short tests, not on 2-hour minis.

1. **Is the filament wet?** Heat to 210, then Motion → Move Axis → Move Extruder 50 mm into the air. Popping, hissing, bubbles or a rough strand mean moisture. Dry it at 45–50 °C for 4–6 h. Wet PLA strings and zits whatever the settings.
2. **Mechanics.** The Bowden couplers at the extruder and the hotend are tight and their clips are in; the tube doesn't move when the extruder retracts. Cut off any filament with feeder bite marks from the earlier jam.
3. **Temperature tower:** `calibration/temp-tower-190-225.gcode` (about 45 minutes).
4. **Retraction test at the temperature from step 3:** `calibration/retraction-test-200C.gcode` is made for 200 °C. For another temperature: `python3 tools/tower_test.py retract --temp 195` (about 25 minutes).
5. Put the results into Cura (the v4 profile's temperature and retraction distance) and print a mini.

## The towers (`tools/tower_test.py`)

Two hollow 15 mm posts, 30 mm apart, on a one-layer base. Every layer prints post A, retracts, crosses the gap and prints post B; the next layer crosses back. That's two retracted travels per layer, like a mini.

- **Bands of 5 mm**, one setting per band. A small groove (walls inset 0.5 mm for 2 layers) starts every band after the first: count grooves from the bottom.
- **Temperature tower:** 225 at the bottom, then 220, 215, 210, 205, 200, 195, 190 at the top. Retraction 5 mm. The new temperature is set at the start of each band without waiting; the hotend settles within the first few layers of the band, so judge the middle of each band.
- **Retraction test:** 3, 4, 5, 6 mm from the bottom, at 35 mm/s, at one temperature.
- **Same as the v4 Cura profile:** flow 95 %, outer wall 25 mm/s, inner 35 mm/s, travel 150 mm/s, bed 65 °C, fan 100 % from layer 2, no Z hop, minimum layer time 12 s (walls slow to ~18 and ~25 mm/s to reach it, as Cura does). Layers are 0.2 mm, which is faster than 0.12; ooze and retraction behave the same.
- **Every loop starts at the back-left corner of its post**, so seam zits line up there, like Cura's Z seam Back.

**Reading them:**

| Look at | Better |
|---|---|
| Hairs and strings across the gap | Fewer |
| Zits at the back-left corners, blobs on the walls | Fewer, smaller |
| Layer strength: try to snap a wall at each band | Doesn't snap easily (too cold snaps) |
| Surface and corners | Matte-smooth, sharp corners (too hot: glossy, droopy corners; too cold: dull, rough) |

Pick the **coolest band that is still strong and smooth**, and the **shortest retraction that leaves the gap clean**. Shorter retraction is also safer against the feeder chewing the filament, which happened once.

## Cura profile v4

`cura/Alex Minis v4 0.12mm Ender 3 Pro.curaprofile` (files in `cura/profile_v4/`). Changes from v3:

| Setting | v3 | v4 | Why |
|---|---|---|---|
| Printing temperature | 210 | **200** | Less ooze; the tower decides the final value |
| First layer temperature | 215 | **205** | Same step |
| Outer wall speed | 20 | **25** | Less time for a hot nozzle to ooze onto the surface |
| Z seam alignment | Sharpest corner | **User specified, Back** | Seam zits in one line at the back, not scattered over the shield |

Unchanged: flow **95 %** (the plaque printed cleanly at 95; 100 adds to blobs), retraction **5 mm at 35 mm/s**, minimum travel 1.5 mm, retract before outer wall, combing within infill, no Z hop.

Import: Cura → Preferences → Configure Cura → Profiles → Import.
