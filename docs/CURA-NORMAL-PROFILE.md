# Plan: a "normal" Cura profile

**Goal (2026-12-06):** a second Cura profile for everyday parts on the same printer (Ender 3 Pro, all-metal hotend, Bowden, 0.4 mm nozzle, PLA at about 200 °C). It should balance detail, filament and print time better than the minis profile, which makes larger parts take far too long. The minis profile (v5) stays as it is for minis.

## Starting point: Upper_W and Upper_L

Both were sliced with Minis v5 at 0.2 mm layers and 8 % infill, and both printed perfectly. They're the baseline to beat.

| | Upper_W | Upper_L |
|---|---|---|
| Size | 122 × 98 × 25 mm | 104 × 118 × 25 mm |
| Cura time | 4 h 04 | 5 h 16 |
| Filament | 11.8 m | 15.2 m |

Where the time goes (my estimate from the G-code; my absolute times run high, but the shares hold):

| Feature | Share of time | Average speed | Set in v5 |
|---|---|---|---|
| Infill (gyroid 8 %) | ~42 % | 38 mm/s | 50 |
| Inner walls | ~24 % | 35 | 35 |
| Outer wall | ~14 % | 25 | 25 |
| Top/bottom skin | ~14 % | 23 | 25 (top 20) |
| Travel and retractions | ~4 % | | 150 |

So nearly everything runs at mini speeds. At 0.2 × 0.4 mm and 50 mm/s, infill only melts about 4 mm³/s. The walls melt even less.

## What limits speed on this printer

1. **How fast the hotend can melt PLA (max volumetric flow).** This is the real ceiling. Beyond it, walls go thin and rough, and then the extruder clicks or grinds. A stock-size heater on an all-metal hotend usually manages roughly 8–12 mm³/s of PLA at 200–210 °C. We haven't measured it, so step 1 does.
2. **Acceleration: firmware caps X/Y at 500 mm/s²** (`DEFAULT_MAX_ACCELERATION {500, 500, 100, 5000}`). Cura's travel acceleration of 1000 gets cut to 500. On short moves (gyroid curves, small islands), acceleration matters more than the speed setting. This can be raised without reflashing: `M201 X1000 Y1000` in the start G-code (step 5).
3. **CPU per move.** The planner stats measured about 325 moves/s. That only matters on tiny segments (≈ 100 mm/s at 0.3 mm per segment), so it isn't a limit for normal parts. The Done screen's stall count will show if it ever becomes one.
4. **Linear Advance is compiled out,** so higher acceleration and speed show up as slightly rounded or bulged corners. Outer walls stay moderate for that reason.

## Settings to change (draft, before any tests)

Retraction stays as in v5 for heat creep safety: cap 10, retraction distance from the retraction test. Everything else in v5 that printed well stays too: flow 95 %, 200 °C, monotonic top, tree supports.

| Area | Minis v5 | Normal draft | Why |
|---|---|---|---|
| Layer height | 0.12 | **0.2** (first layer 0.2) | Upper_W/L show 0.2 looks good on this printer |
| Line width | 0.4 (outer 0.38) | **0.42**, infill **0.45** | Slightly fewer lines; outer wall stays sharp |
| Walls | 3 | **3** (1.26 mm) | Strong enough for parts; 2 to save time only for decorative parts |
| Top / bottom | 0.84 / 0.6 | **0.8 / 0.6** (4 / 3 layers) | |
| Infill | gyroid 8 % | **gyroid 12 %** (also try cubic) | 8 % was fine for these; 12 % is a safer default for parts |
| Infill layer thickness | 0.2 | **0.4** (infill every other layer) | Half the infill moves, so less acceleration overhead; capped by melt rate |
| Outer wall speed | 25 | **35** | |
| Inner wall speed | 35 | **60** | |
| Infill speed | 50 | **from step 1**, about 60–80 | Keep below max flow (0.4 × 0.45 × v) |
| Top/bottom speed | 25 (top 20) | **45** (top 35) | |
| First layer | 20 | **20** | Unchanged: adhesion |
| Travel | 150 | **150** | |
| Acceleration print / outer / travel | 500 / 400 / 1000 | **1000 / 500 / 1500** (needs step 5) | Real effect only after M201 is raised |
| Minimum layer time | 12 s | **8 s** | Big layers never hit it; small tops still cool |
| Combing | Within infill, max 10 mm | **Not on Outer Surface**, max **0** (no limit) | Far fewer retractions, so less wear and heat creep, and faster |
| Retract before outer wall | forced | **off** (Cura default) | That was a mini zit fix |
| Z seam | Back | **Sharpest corner, Smart hiding** | Hides the seam in corners on parts |
| Skirt | 3 lines | **2 lines** | |
| Temperature | 200 | **200–210, from step 1** | More flow may need 5–10 °C more |

Rough expected gain: walls and skin about 1.6× faster, infill limited by the melt rate. My guess is **Upper_W from 4 h 04 to about 2 h 15–2 h 45** by Cura's estimate. Step 3 checks this on the real files.

## Steps

0. **Before starting:** retraction test (2–5 mm) and temperature tower from [CALIBRATION.md](CALIBRATION.md). The normal profile uses the same retraction distance.
1. **Measure max volumetric flow.** New `tools/tower_test.py flow` mode: a one-wall cylinder printed as a spiral, with bands of rising flow (4, 6, 8, 10, 12, 14 mm³/s) set through the speed. One print at 200 °C and one at 210 °C, about 15 minutes each. Read the band where the wall goes thin or rough, or the extruder clicks. Use **80 % of that** as the ceiling for every speed in the profile.
2. **Build "Alex Normal v1 0.2mm"** (`cura/profile_normal_v1/` + `.curaprofile`). The draft table above, with speeds set from step 1.
3. **Check on paper.** You re-slice Upper_W (and Upper_L) with it and put the files on the SD card. I compare time, filament, retraction count and per-feature speeds with the v5 files, and look for any feature whose speed goes over the flow ceiling.
4. **Test print.** First a 20 mm calibration cube: dimensions within ±0.1 mm, corners, top surface. Then a real part. Afterwards, read the Done screen: real time against Cura's, and no stalls.
5. **Optional: acceleration.** Put `M201 X1000 Y1000` in the start G-code (no reflash; not saved to EEPROM). Print a ringing test, a thin tall box with a notch, to check for ghosting. The minis profile sends its own M204 values (500/400), so minis keep printing at 500. Their travel goes from 500 to the 1000 they already ask for.
6. **Optional: Draft 0.28 variant** for jigs and prototypes, once Normal v1 is settled. Same settings, 0.28 layers, speeds rechecked against the flow ceiling (0.28 × 0.45 × v).
7. **Docs:** results into this file, the profile table into CALIBRATION.md or the README, and the files in `cura/`.

Firmware: nothing to change. Step 5 is a G-code setting, and the firmware work stays paused.
