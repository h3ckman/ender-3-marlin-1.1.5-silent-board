# Calibrating for minis: zits and strings

**Why (2026-12-05):** the Paladin Crusader (v3 profile, flow 100 %) came out covered in zits, with fine strings over the base. The firmware wasn't the cause: the Done screen showed **no stalls**, cpu 325 moves/s, and real time 2:00 against Cura's 2:05. Zits from the firmware happen when the motion queue runs dry and the nozzle pauses mid-wall; the planner stats rule that out.

**What it is:** plastic oozing from the nozzle. A mini has several separate parts on many layers (sword, head, shield, arms), so every layer has several retract, travel and restart cycles. Whatever oozes during them lands on the surface. The grotes plaque, one continuous outline per layer, printed without zits on nearly the same settings. Slow outer walls (20 mm/s) and the 12 s minimum layer time give a hot nozzle more time to ooze.

## Order

Change one thing at a time, on short tests, not on 2-hour minis.

1. **Is the filament wet?** Heat to 210, then Motion → Move Axis → Move Extruder 50 mm into the air. Popping, hissing, bubbles or a rough strand mean moisture. Dry it at 45–50 °C for 4–6 h. Wet PLA strings and zits whatever the settings.
2. **Mechanics.** The Bowden couplers at the extruder and the hotend are tight and their clips are in; the tube doesn't move when the extruder retracts. Cut off any filament with feeder bite marks from the earlier jam.
3. **Temperature tower:** `calibration/temp-tower-190-225.gcode` (about 45 minutes).
4. **Retraction test at the temperature from step 3:** `calibration/retraction-test-200C.gcode` (2, 3, 4, 5 mm) is made for 200 °C. For another temperature: `python3 tools/tower_test.py retract --temp 195` (about 25 minutes).
5. Put the results into Cura (the v6 profile's temperature and retraction distance) and print a mini.

## The towers (`tools/tower_test.py`)

Two hollow 15 mm posts, 30 mm apart, on a one-layer base. Every layer prints post A, retracts, crosses the gap and prints post B; the next layer crosses back. That's two retracted travels per layer, like a mini.

- **Bands of 5 mm**, one setting per band. A small groove (walls inset 0.5 mm for 2 layers) starts every band after the first: count grooves from the bottom.
- **Temperature tower:** 225 at the bottom, then 220, 215, 210, 205, 200, 195, 190 at the top. Retraction 5 mm. The new temperature is set at the start of each band without waiting; the hotend settles within the first few layers of the band, so judge the middle of each band.
- **Retraction test:** 2, 3, 4, 5 mm from the bottom, at 35 mm/s, at one temperature. (It was 3–6 mm; 6 mm is asking for a jam on the all-metal hotend.)
- **Same as the v4 Cura profile:** flow 95 %, outer wall 25 mm/s, inner 35 mm/s, travel 150 mm/s, bed 65 °C, fan 100 % from layer 2, no Z hop, minimum layer time 12 s (walls slow to ~18 and ~25 mm/s to reach it, as Cura does). Layers are 0.2 mm, which is faster than 0.12; ooze and retraction behave the same.
- **Every loop starts at the back-left corner of its post**, so seam zits line up there, like Cura's Z seam Back.

**Reading them:**

| Look at | Better |
|---|---|
| Hairs and strings across the gap | Fewer |
| Zits at the back-left corners, blobs on the walls | Fewer, smaller |
| Layer strength: try to snap a wall at each band | Doesn't snap easily (too cold snaps) |
| Surface and corners | Matte-smooth, sharp corners (too hot: glossy, droopy corners; too cold: dull, rough) |

Pick the **coolest band that is still strong and smooth**, and the **shortest retraction that leaves the gap clean**. Shorter retraction is also safer against heat creep and the feeder chewing the filament, which happened twice (see below).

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

## Jams: heat creep and chewed filament (Crusader on v4, 2026-12-05)

New PLA and v4 fixed most of the zits, but the print failed again: the feeder chewed through the filament and it had to be pulled out of the tube. Same failure as the v3 attempt.

**What the G-code shows** (`CE3PRO_paladin_crusader2_rb.gcode`, v4 settings):

- 2,365 retractions of 5 mm for 1.87 m of filament: one every 0.8 mm.
- They bunch up on the top of the base and the feet. Layer 31 (Z 3.92, the base's top skin) has 157 retractions in about 3.5 minutes; layers 31–35 have 553 in about 12 minutes.
- So the same few millimetres of filament go back and forth through the feeder gear up to **65 times**, and 120 mm of the filament pass it 20 times or more. Each pass also pulls soft plastic up into the heatbreak.
- Cura's *Maximum Retraction Count* was at its default (90 per 5 mm of filament), so nothing limited this.
- **Confirmed:** the print failed at about 4–6 mm, exactly where the retractions bunch up.

**Why it jams here:** the hotend is all-metal with a Bowden tube. In an all-metal hotend the plastic touches the metal heatbreak, not a PTFE liner. PLA gets sticky at 60–100 °C, which is the temperature of the heatbreak. Long, frequent retractions pull molten PLA up into it, where it sets as a plug. The extruder then pushes against the plug, slips, and grinds a notch in the filament. Whichever starts it, the cure is the same: fewer and shorter retractions and a well-cooled heatbreak.

**Tell them apart by the end of the filament you pulled out:**

| End of the filament | Means |
|---|---|
| Bulb or long plug, fatter than 1.75 mm, shaped like the heatbreak | Heat creep |
| Thin disc or flange at the tip | Gap between the tube and the heatbreak (tube not seated, coupler slipping) |
| Normal thin tip, notch ground further up | Feeder slipping; nozzle partly blocked, or extruder arm/tension problem |

**Hardware checks before the next print:**

1. **Heatsink fan** (the hotend fan that runs whenever the printer is on): spins fast from power-on, no dust or strings in it, the shroud is on. During a print the heatsink should be only warm to the touch.
2. **Clear the hotend completely:** heat to 220 and push/pull out what's left, then do cold pulls (heat to 220, push some in, cool to 90, pull hard) until the tip comes out clean.
3. **Heatbreak:** if it's a Micro Swiss-style hotend, the heatbreak should have thermal paste where it threads into the heatsink and its set screw should be snug.
4. **Bowden tube end at the hotend:** cut square, pushed all the way in, clip in place. If the tube moves when the extruder retracts, replace the coupler.
5. **Extruder:** brush the chewed PLA dust out of the gear teeth. Look for a crack in the plastic extruder arm next to the pivot screw (a very common failure on Ender 3 Pros); a cracked arm slips.
6. Cut off all filament with bite marks.

## Cura profile v5

`cura/Alex Minis v5 0.12mm Ender 3 Pro.curaprofile` (files in `cura/profile_v5/`). v4 plus:

| Setting | v4 | v5 | Why |
|---|---|---|---|
| Maximum Retraction Count | 90 (default) | **10** | At most 10 retractions per 5 mm of filament |

On the Crusader this removes 655 of the 2,365 retractions, almost all on the base top and feet (layers 25–35), and the worst spot of filament goes from 65 passes through the gear to 15. The skipped retractions may leave a few strings on the base top and feet; the figure above them is untouched.

The window (*Minimum Extrusion Distance Window*) follows the retraction distance, so it stays right when you change the distance.

Then set **Retraction Distance** to the winner of the retraction test (2–5 mm). On this all-metal Bowden hotend, pick the shortest one that's clean enough; 3–4 mm is typical.

If it still jams after that, the next lever is **Combing Mode** "Not on Outer Surface" (currently "Within Infill"), so travels inside the model stop retracting.

## Cura profile v6 (2026-12-07)

`cura/Alex Minis v6 0.12mm Ender 3 Pro.curaprofile` (files in `cura/profile_v6/`). v5 with **Maximum Retraction Count 15** (was 10), the same raise as Normal v2, for fewer strings and zits on detailed parts.

Checked on paper with `tools/cura_slice` (the profile as is, no per-print changes):

| Model | v5 retractions | v6 retractions | Worst spot, passes per 5 mm of filament | Time |
|---|---|---|---|---|
| Crusader (rb) | 699 | 981 | 10 → 15 | 1 h 16 → 1 h 18 |
| 5 × 5 pin grid | 1,273 | 1,902 | 9 → 14 | 1 h 36 → 1 h 40 |

**Watch the Crusader's base top and feet.** All 23 spots that reach 12 or more passes are at 2–6 mm, the same height where v4 jammed (v4 reached 65 there). 15 is still far below that, but if v6 jams or the filament shows bite marks around that height, go back to v5 for that model, or switch combing to "Not on Outer Surface" (end of the v5 section above).
