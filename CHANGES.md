# Changes vs. upstream Marlin 2.1.3

This repo is a fork of [MarlinFirmware/Marlin](https://github.com/MarlinFirmware/Marlin). Branch **`ender3pro-v115`** is the upstream `2.1.3` tag plus these commits:

| Commit | What |
|---|---|
| `e21549b` | Unmodified `Creality/Ender-3 Pro/CrealityV1` example config from Configurations `2.1.3` |
| `d563d2a` | Our config changes (tables below) |
| `58b25a4` | First SD menu fix attempt: saves the clicked file at click time. Based on a wrong diagnosis, and it didn't fix the bug. |
| `e2f8950` | Printer docs (README, FLASHING.md, this file), the built `firmware/` hex files, the 2020 `backup/` and `tools/` |
| `5b4f534` | The real SD menu fix: open the picked file by its directory entry, not its 8.3 name (see below) |

To see the config changes as a diff:

```bash
git diff e21549b d563d2a
```

To see everything we've changed in the firmware source from upstream:

```bash
git diff 2.1.3 -- Marlin
```

The example already provides and is unchanged for:
- Board `BOARD_MELZI_CREALITY`.
- Bed 235×235, Z 250.
- Endstops and homing directions.
- `CR10_STOCKDISPLAY` (the stock 12864 LCD with a knob).
- `EEPROM_SETTINGS`.
- Thermal runaway protection for the hotend and bed (`THERMAL_PROTECTION_HOTENDS` / `_BED`).
- Junction deviation 0.08 mm, with `CLASSIC_JERK` off.
- Babystepping.
- SD support.

## Configuration.h

| Setting | Example | Ours | Why |
|---|---|---|---|
| `X/Y/Z/E0_DRIVER_TYPE` | `A4988` | `TMC2208_STANDALONE` | The V1.1.5 Silent board has TMC2208 drivers soldered on. This sets the step-pulse and direction-setup timing for TMC drivers, which matters for LA's E pulse train. Evidence: Marlin's own **Ender-5 Pro** example uses the same Silent board, and its only difference from the A4988 Ender-5 is this line. So no direction inversion changes are needed. |
| `DEFAULT_AXIS_STEPS_PER_UNIT` | `{80,80,400,93}` | `{80,80,400,97.40}` | Your calibrated E-steps. |
| `DEFAULT_MAX_FEEDRATE` | E = 25 | E = 50 | 25 silently capped Cura's 40 mm/s retraction. |
| `DEFAULT_RETRACT_ACCELERATION` | 500 | 1000 | Carried over from the handoff. Faster, crisper retracts. |
| `DEFAULT_KP/KI/KD` | 21.73 / 1.54 / 76.55 | 29.84 / 1.96 / 55.47 | Your existing PID values. Retune for the all-metal hotend: `M303 E0 S210 C8 U1`, then `M500`. |
| `LCD_BED_TRAMMING` | off | on | Cheap (~1 KB) "Bed Tramming" menu that moves to the four corners. Not mesh leveling. |
| `PREHEAT_1` (PLA) | 185 / 45 | 210 / 60 | Matches your Cura profile. |
| `PREHEAT_2` (ABS) bed | 70 | 75 | Matches your old `M145 S1`. |
| `STRING_CONFIG_H_AUTHOR` | thisiskeithb | Alex H | Shows in `M115`, so you can tell which build is installed. |

The example already matches the remaining handoff values: max acceleration `{500,500,100,5000}`, print and travel acceleration 500, and XY max feed rate 500.

## Configuration_adv.h

| Setting | Example | Ours | Why |
|---|---|---|---|
| `LIN_ADVANCE` | off | off (on until 2026-12-05; compiled out because K stayed 0) | Marlin PR #24533 (merged 2022-07-31, included in 2.1.3) generates all E steps as one pulse train. Previously two overlapping trains made TMC2208/2225 drivers in standalone stealthChop go to sleep, which matches the extruder stopping in issue #16076. The fix is in the shared stepper code, not tied to one platform, and has no settings to configure. The driver type change above supplies the TMC step timing. |
| `ADVANCE_K` | 0.22 | 0.00 | K = 0 means LA is compiled in but has no effect until you tune it (`M900 Kx.xx` in Cura's start G-code). |
| `EMERGENCY_PARSER` | off | on | `M112`, `M108` and `M410` act immediately, even when the command queue is full. |
| `ARC_SUPPORT` | on | off | Saves about 3.2 KB of flash. Cura doesn't emit G2/G3 arcs. |
| `PIDTEMPBED` | off (bang-bang) | **on**, `462.10 / 85.47 / 624.59` | Bang-bang switches the bed fully on or off every 5 s, so the glass bed's temperature saws up and down; on fine layers that can show as faint regular banding. PID holds it steady. Starting values are from Marlin's Ender-3 V2 example (same 24 V 235 mm bed); tune with `M303 E-1 S65 C8 U1`. Bed thermal runaway protection is unchanged. Costs 2.1 KB of flash. |
| `SHOW_BOOTSCREEN` | on | off | The 3-second power-on splash (Creality dragon and Marlin logo). Frees 912 bytes for bed PID and the planner stats, and the printer is ready 3 s sooner. The status-screen logo stays. |

### LCD overhaul settings (see `docs/ui/UI-OVERHAUL-PLAN.md`)

| Setting | Was | Now | Why |
|---|---|---|---|
| `LCD_INFO_MENU` | on | off | Replaced by the new one-page About (saves ~2.2 KB) |
| `PID_EDIT_MENU` | on | off | Autotune is enough; `M301`/`M304` still set values (saves ~2 KB) |
| `PREHEAT_2_*` (ABS) | ABS 240/75 | removed | Open-frame printer; frees flash |
| `PREHEAT_1` | PLA 210/60, fan 255 | **210/65, fan 0** | Matches the Cura profile; no part fan while preheating |
| `ENDER_STATUS_SCREEN` | – | **on** | New state-based home screen, confirm screen, Print again, About |
| `CUSTOM_MENU_MAIN` | off | **"Filament"**: Purge 50mm, Unload then pull | |
| `CUSTOM_MENU_CONFIG` | off | **"Maintenance"**: park + heat 240 for a nozzle swap, autotune nozzle / bed PID, E-steps 100 mm test | |
| `EEPROM_CHITCHAT` | on | off | 676 bytes, to fit below the real boot section (see Bootloader boundary). `M503` still reports settings. |
| `HOST_KEEPALIVE_FEATURE`, `AUTO_REPORT_TEMPERATURES`, `EXTENDED_CAPABILITIES_REPORT` | on | off | Host-only extras, off to fit the menus. A host still works by polling `M105`; `M115` (basic) stays. |
| `PRINTJOB_TIMER_AUTOSTART` | on | off | An `M109` in a menu script started a print job nothing ended. SD prints start/stop the timer with `M24`/`M1001`; host prints need `M75`/`M77`. |
| `CUSTOM_VERSION_FILE` | off | `Version.h` | `M115` reports `Marlin 2.1.3 h3ckman <commit>` and this repo's URL |

All other on-printer editors (speed, acceleration, jerk, steps/mm, home offsets, preheat presets, Initialize EEPROM, Tune → Advance K) are kept on purpose.

## Source changes

### SD menu prints the file you picked (`Marlin/src/sd/cardreader.*`, `Marlin/src/lcd/menu/menu_media.cpp`)

**Symptom (2026-12-04):** picking `CE3PRO_grotes-plaque-6.gcode` showed it on the "Start Print …?" screen. After confirming, the printer started `CE3PRO_Planetary Gear`. Other files printed correctly.

**Cause:** every file on a FAT card has a hidden short name (8 characters plus a 3-letter extension, like `CE3PRO~4.GCO`) as well as the long name you see. They're supposed to be unique. `M20` showed three different files on the card all named `CE3PRO~4.GCO`, written that way by the Mac. Upstream Marlin starts a menu print with `M23 <short name>`, which opens the **first** file with that name. Upstream `bugfix-2.1.x` has the same code as of 2026-12-04.

**First attempt (`58b25a4`), wrong:** I assumed the menu's "current file" changed between the click and Print. Saving the file at click time didn't help, because the print was still opened by short name.

**Fix (`5b4f534`):** when you click a file, the menu also remembers its position in the folder (the directory entry). Print opens exactly that entry with the new `CardReader::openAndPrintFileEntry()`, then starts it with `M24`. It checks that the opened entry still has the expected short name, so if the card changed in between it fails instead of printing the wrong file. It costs 482 bytes of flash and 4 bytes of RAM.

Printing by name over USB (`M23` from a host such as OctoPrint) is unchanged and would still hit the duplicate. Reformatting the card or re-copying the files usually gives them unique short names again.

### Planner stats: does the 8-bit CPU keep up? (`Marlin/src/feature/planner_stats.*`, `M9000`)

**Why:** a blob or zit can come from the slicer (ooze, seams) or from the firmware: if the motion queue runs dry mid-print, the nozzle stops for a moment with the extruder still pressurised. On a 16 MHz ATmega1284P, dense G-code (lots of short moves) plus a slow LCD redraw can cause that. Instead of guessing, this build measures it before any speed-up work.

**What it records**, from the start of each print job to its end:

| Counter | Meaning |
|---|---|
| `blocks` / `low` / `slowed` | Moves planned; moves planned with fewer than 2 others waiting (queue nearly empty); moves stretched by `SLOWDOWN` because the queue was under half full |
| `starves` | The stepper wanted a move and the queue was empty, for under 2 s, without a command asking for it. Total and longest time stopped are reported too. |
| `during lcd / heat / read / gcode / other` | What the main loop was doing at the moment each starve began: LCD redraw (`ui.update()`), the heater task, reading commands from SD or serial, processing G-code and planning, or something else. This points at the fix. |
| `cmd queue empty` | Starves where the command queue was empty too (SD reading or parsing is the bottleneck, not planning) |
| `sync stops` | Stops caused by a command that waits for all moves to finish (`M400`, `G4`, `M900`, `M84` …). Cura's G-code has none mid-print, so these should be only a handful at the start and end. |
| `long stops` | Stops of 2 s or more: heating waits, pauses. Not counted as starves. |
| `max ms idle / lcd` | Longest single pass of `idle()`, and of the LCD update inside it |
| `cpu per move` / `Cap` (an upper bound: it leaves out the main loop's other work, SD reads and LCD) | CPU time per G0/G1 from parsing to planned, leaving out waits for a free planner slot (average and max), the planning step alone, and the resulting sustainable moves per second. Compare with the move rates `tools/gcode_analyze.py` reports for a file. |

**How to read it:** after every print the LCD status line shows `Stv<starves> L<during LCD> G<during G-code> Slw<slowed> Lcd<max LCD ms> Cap<moves/s>`, and the full report goes to serial. Send `M9000` any time for the report (`M9000 R` also resets it). `Stv0` means the queue never ran dry and the firmware isn't causing blobs. Starves mostly during `lcd` point to `LIGHTWEIGHT_UI` or a slower status refresh; mostly during `gcode` point to planner and parser speed-ups; `cmd queue empty` points to the SD read path.

**How:** the stepper interrupt notes when the queue goes empty and when the next move is handed over (`Planner::get_current_block()`). The main loop marks its current phase in one byte, and `planner.synchronize()` marks deliberate drains. Counts reset in `Marlin::startOrResumeJob()` for a new job and are reported once when the job stops (`M77`, which `M1001` runs at the end of an SD print; `PRINTJOB_TIMER_AUTOSTART` is now off). It adds 2.7 KB of flash and 74 bytes of RAM, and does nothing outside a print job except the empty check and two timer reads per command.

**Reviewed before flashing** by a second, independent pass. It found and we fixed: the LCD summary could overflow its 40-byte buffer on a long print (now `snprintf_P` into 64 bytes); the end-of-job report never ran because the heaters-off auto-stop ended the job before `M77`; and a `G92` during a stop counted one stall twice. Known limits: sending `M9000` mid-print blocks for about 25 ms while it prints (this board has no serial transmit buffer), so it can cause a starve itself; every print shows a sync stop or two from the end G-code.

Marlin already holds back LCD redraws while the queue holds less than twice the longest redraw time (`MarlinUI::update()`), so starves during `lcd` are expected to be rare; the CPU time per move is the more likely limit.

### LCD overhaul (`Marlin/src/lcd/dogm/status_screen_ender.cpp`, `Marlin/src/feature/job_info.*`)

- **Home screen by state.** Idle (big temperatures, last print card), heating (big nozzle temperature, bars, "ready in"), printing (big time left, progress bar, layer x/y, Z, temperatures; the bottom line turns inverted only for abnormal speed, flow or stalls), done (result, real time vs Cura's estimate, stalls and CPU). Replaces the stock DOGM status screen.
- **Smart time left.** The SD reader passes Cura's full-line comments (`;TIME:`, `;LAYER_COUNT:`, `;LAYER:`, `;TIME_ELAPSED:`, `;Filament used:`, `;Layer height:`, `;MINX…`) to `JobInfo`, which scales Cura's remaining estimate by how the print has really gone so far. Host test: within 11 s per layer on a real file.
- **Confirm screen.** Picking a file reads its first 2 KB (a separate file object, by directory entry, checked against the short name) and shows Cura's estimate, a corrected "real ~" from the last print, filament, layers, model size and layer height.
- **Print again** in the main menu, through the confirm screen.
- **About printer**, one scrolling page: firmware and commit, hardware, E-steps, K, uptime and reset cause, free RAM, USB host activity, last print.
- **`M115`** reports `2.1.3 h3ckman/ender3pro-v115 <commit>` and this repo's URL (`buildroot/share/PlatformIO/scripts/git-rev.py` adds the commit, with "+" for uncommitted changes).
- **Chimes** (menu preheat done; print done) and a **layer-1 hint** for live Z babystepping.
- **Debugging:** `tools/ui_tests/run_jobinfo_test.sh` runs the real parsing code on a Cura file on the Mac. See `docs/ui/DEBUGGING.md`.

## Decided against
- **Mesh bed leveling.** You level manually with your own G-code.
- **Firmware retraction (`FWRETRACT`).** Cura handles retraction, and the retraction-tower plugin needs firmware retraction off.
- **S-curve acceleration.** It costs flash, and with acceleration capped at 500 the benefit is negligible.
- **Input shaping.** Too heavy for the 8-bit CPU and RAM at these step rates. Not worth it at 500 mm/s² anyway.
- **`SMOOTH_LIN_ADVANCE`.** It needs a 32-bit CPU (`SanityCheck.h`).
- **`CLASSIC_JERK`.** Junction deviation is the 2.1 default and works correctly with LA. Your old `M205 X10 Y10` jerk doesn't apply any more.

### Round 2: status screen, live Z, halt screen (`status_screen_ender.cpp`, `job_info.*`, hooks in `marlinui.cpp`, `temperature.cpp`, `MarlinCore.cpp`)

Plan and measured costs: [docs/FIRMWARE-OVERHAUL-2.md](docs/FIRMWARE-OVERHAUL-2.md). Mockups: `docs/ui/round2/`.

- **Planner queue 32 moves** (`BLOCK_BUFFER_SIZE`, `8190ae9`): more look-ahead on dense detail. RAM only.
- **Icons** (`ender_icons.h`, generated by `tools/lcd_mockup/icons.py`): nozzle, bed, fan, clock, layers, Z, warning.
- **Sparkline:** the last 76 s of nozzle temperature (the bed during a bed autotune), one sample a second, with the target dotted. Sampled while the status screen is showing.
- **Splash:** 2.5 s after power-up, unless a job is running.
- **Live Z on layer 1:** while `;LAYER:0` (Cura's first layer) prints, the knob babysteps Z by 0.01 mm per detent, at most ±1 mm; the footer shows the total. From layer 2 the knob sets the speed again. Double-click babystepping still works on any layer. The total isn't saved: put a lasting change into the Z offset or Cura.
- **Autotune progress:** `M303` (and the Maintenance menu's autotune items) shows the cycle, a progress bar, time left and the sparkline.
- **Cooling countdown:** the Done screen shows a bar to 35 °C, "safe in ~N min", and chimes once when the bed reaches it.
- **Sounds:** one high note when the first layer finishes; print done and preheat done as before.
- **Halt screen and alarm** (`065e13b`): heating failed, thermal runaway, MAXTEMP and MINTEMP show the likely cause and next step; other halts show Marlin's message. After heaters and steppers are off, the halt loop beeps until the knob is clicked. Thermal protection is unchanged.

### Table-driven menus (`ENDER_TABLE_MENUS`, `lcd/menu/menu_table.*`, `menu_advanced.cpp`)

Marlin's menu macros generate a block of code for every menu line. A converted menu is instead a PROGMEM list of 16-byte rows drawn by one routine, which opens Marlin's own edit screens with the same callbacks. Upstream's code stays behind `#if DISABLED(ENDER_TABLE_MENUS)`.

- **Converted (`5217cac`):** Max Speed, Acceleration, Steps/mm. −1,732 bytes, engine included.
- **Converted (`e33ac16`):** Tune, Temperature, Preheat PLA settings, Advanced Settings → Temperature and → Filament. −2,552 bytes. Rows can be hidden per call (Cooldown only while heating) and can edit a copy that a setter applies (nozzle target, fan), as upstream does.
- **Converted (`48168e59ee`):** Advanced Settings, Configuration, Motion, Move. −2,288 bytes. Phase 4 total −6,576. Main, the SD file browser and the confirm screen stay upstream code.
- **Difference from upstream:** print, retract and travel acceleration can be set up to 99,000 instead of being capped at the largest axis maximum. The planner still limits each axis.
- An `#error` stops the build on configs the tables don't cover (more axes or extruders, edit limits).

## Bootloader boundary: why the limit is 129,024 bytes, not 130,048 (`ini/avr.ini`, `boot-pad.py`)

The chip's boot section on this board starts at **0x1F800** (BOOTSZ = 1024 words): Optiboot is in its top 1 KB at 0x1FC00 and the 1 KB below is empty. Resets start at 0x1F800. PlatformIO's limit of 130,048 bytes assumes a 1 KB boot section, so the 129,550-byte LCD build (2026-12-05) put code at 0x1F800. After every reset the chip ran that code instead of Optiboot: sometimes Marlin started, sometimes it hung with a blank blue screen, and USB flashing stopped working. Recovery needs an ISP programmer: see [docs/RECOVERY-ISP.md](docs/RECOVERY-ISP.md).

- `board_upload.maximum_size = 129024` for the `melzi_optiboot*` envs, so the build fails instead of reaching 0x1F800.
- `buildroot/share/PlatformIO/scripts/boot-pad.py` makes every `firmware.hex` also write `jmp 0x1FC00` plus 0xFF into 0x1F800–0x1FBFF, so stale bytes from a larger old build can't hijack the reset. It never touches Optiboot at 0x1FC00.
- `tools/make_isp_image.py` builds a full-chip image (firmware + gap + this board's Optiboot from the 2020 dump) for ISP: `firmware/ender3pro-v115-marlin2.1.3-isp-full.hex`.
- `EEPROM_CHITCHAT` is off (676 bytes) so the LCD overhaul fits under the new limit.

## Build results (`melzi_optiboot_optimized`, limit 129,024 bytes since 2026-12-05; was 130,048)

The bootloader was confirmed on 2026-12-04 as **Optiboot at 115200** (FW 4.5, signature 1E 97 05).

| Build | Flash | RAM |
|---|---|---|
| **Round 2 + table menus (phase 4 done)** (current `firmware/ender3pro-v115-marlin2.1.3.hex`, `1f3010f`; `-isp-full.hex` adds Optiboot) | **122,050 (6,974 free of 129,024)** | **6,930 (42.3%)** |
| Round 2 + table menus steps 1–2 (`59f002a`) | 124,342 (4,682 free) | 6,930 (42.3%) |
| Round 2 + table menus step 1 (`ae48feb`) | 126,898 (2,126 free) | 6,930 (42.3%) |
| Round 2: queue 32, status screen round 2, halt screen (`065e13b`) | 128,630 (394 free) | 6,946 (42.4%) |
| Main build, LA compiled out (`97a9f43`) | 124,684 (4,340 free) | 5,406 (33.0%) |
| LA build, LCD overhaul, below 0x1F800 (`f3c508c`) | 128,866 | 5,591 |
| LA build, LCD overhaul, commit `3c92ca0` (flashed 2026-12-05; **reached 0x1F800, bricked the USB bootloader**) | 129,550 | 5,591 |
| LA build, planner stats + bed PID (flashed 2026-12-05) | 127,756 (98.2%) | 5,231 (31.9%) |
| LA build, SD fix + planner stats (first version) | 125,378 (96.4%) | 5,169 (31.5%) |
| LA build, with the directory-entry SD fix (flashed 2026-12-04) | 123,768 (95.2%) | 5,119 (31.2%) |
| No-LA build, with the directory-entry SD fix | 119,664 (92.0%) | 4,934 (30.1%) |
| LA build with only the first SD attempt (flashed 2026-12-04 evening) | 123,286 | 5,115 |
| LA build before any SD change (the first flash) | 123,254 | 5,036 |

The only build warning is `REINIT_NOISY_LCD is probably not required`. It comes from the stock example and is harmless.

## Rebuilding

From the repo root:

```bash
pio run -e melzi_optiboot_optimized
```

The output goes to `.pio/build/melzi_optiboot_optimized/firmware.hex`. Linear Advance is compiled out (`//#define LIN_ADVANCE` in `Marlin/Configuration_adv.h`); with it back on, the build no longer fits.

**Changing the firmware:** commit on `ender3pro-v115` and push. Rebuild, copy the `.hex` into `firmware/` and update `firmware/SHA256SUMS`.

**Moving to a newer Marlin:** fetch the new release tag from upstream (`git fetch https://github.com/MarlinFirmware/Marlin.git tag 2.1.4`), then rebase our commits onto it: `git rebase --onto 2.1.4 2.1.3`. Then re-check the config against that release's CrealityV1 example.
