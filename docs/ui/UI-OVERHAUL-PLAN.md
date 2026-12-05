# LCD and menu overhaul plan

The goal is a printer that tells you what you need at a glance, from across the room, in every situation: idle, heating, printing, done, and when something is wrong. Then come menus that put the things you actually do first, and an About section that's useful whether you're printing, maintaining a host server, or upgrading hardware.

Mockups (pixel-accurate, drawn with Marlin's own 5×7 font, on the stock 128×64 ST7920 LCD):

![LCD mockups](lcd-mockups.png)

Regenerate or edit them with `tools/lcd_mockup/` (see the end of this file).

## The constraint: flash, not effort

The ATmega1284P has 130,048 bytes for firmware (Optiboot takes the rest). The current LA build uses **127,756 bytes, so 2.3 KB is free**. Everything below is planned against that number. "Measured" means built and checked; "estimate" means my sizing before writing the code.

**Where flash goes today (measured, by symbol):**

| Area | Bytes |
|---|---|
| **Menus** (all `menu_*` screens and edit items) | **26,218** |
| Planner and stepper | 20,847 |
| G-code handlers | 18,354 |
| SD card and FAT | 7,794 |
| Serial and number printing | 5,331 |
| Temperature control | 5,221 |
| Other UI (beeper, encoder, UI core) | 5,194 |
| EEPROM settings | 5,161 |
| Display driver (u8g, ST7920) | 4,542 |
| **Status screen** (the home screen) | **3,214** |
| Fonts | 2,286 |

The menus are the big pool. The home screen itself is small, so a better one costs little extra. The room has to come from menu items you don't use; you've chosen to keep the on-device settings editors, so the reclaim is smaller and the budget tighter.

**Reclaim options (measured, each against the current build):**

| Change | Saves | What you lose |
|---|---|---|
| `SLIM_LCD_MENUS` | 4,352 | LCD editing of speed/accel/jerk limits, home offsets, preheat presets, "Initialize EEPROM", Tune → Advance K. **Not used: you want these editable on the printer.** |
| Stock "Info" menu off (replaced by the new About) | 2,246 | Marlin's generic info screens |
| `PID_EDIT_MENU` off | 2,008 | Typing PID numbers on the LCD. Autotune stays; `M301`/`M304` still work. |
| ABS preset off | 280 | ABS preheat (no enclosure: ABS isn't practical anyway) |
| **Info + PID edit + ABS together (the plan)** | **4,550** | |
| Info + ABS only, keeping PID editing | 2,528 | |
| All four together, including slim menus (rejected) | 9,516 | |
| `SPEAKER` off (plain beeper) | 1,598 | Tones and melodies; beeps stay. Not recommended: chimes are part of the plan. |
| Host capabilities report off | 1,220 | Hosts like OctoPrint auto-detecting features. Keep if you plan a host. |
| Bed tramming menu off | 1,416 | Not recommended: you use it. |
| Status logo off | 112 | The new screens don't use it anyway |

**Costs of optional features (measured):**

| Feature | Costs |
|---|---|
| `PRINTCOUNTER` (print count, hours, filament, service reminders) | 2,686 |
| Marlin's full pause/park/filament-change (`ADVANCED_PAUSE_FEATURE`) | ~7,000 (overflows the chip by 4.7 KB) |

Keeping the on-device editors and reclaiming Info + PID edit + ABS leaves **about 6.8 KB** for new work. If no host will be used, turning the capabilities report off adds about 1.2 KB more.

## 1. The home screen

### Principles
1. **One hero number per state**, in big 8×13 digits (a custom digit set, about 170 bytes): time left while printing, temperatures while idle or heating.
2. **Show exceptions, not defaults.** Speed 100 %, flow 100 %, fan as sliced, and X/Y position are noise during a print, so they're hidden. They appear, inverted on the bottom line, only when they're not normal ("speed 120 %", "2 stalls", "nozzle 203° → 210").
3. **The screen changes with the printer's state**, instead of one layout trying to serve everything.
4. **Use what Cura already writes** into every file: `;TIME:`, `;Filament used:`, `;Layer height:`, `;MINX/MAXX…`, `;LAYER_COUNT:`, and `;LAYER:n` / `;TIME_ELAPSED:` at every layer.
5. Drop the decorative bitmaps (logo, heater icons, fan animation, SD icon). One thermometer glyph is enough.

### States
| State | Hero | Also shows |
|---|---|---|
| **Idle** | Nozzle and bed temperature, big | "off" or the target; the **last print** card (name, result, real time, stalls) |
| **Heating** | Nozzle temperature, big, with a bar to the target | Bed bar, **"ready in ~1:40"** from the measured heating rate, which file starts next |
| **Printing** | **Time left**, big | File name and %, a full-width progress bar, **layer 18/32** and Z, temperatures, real elapsed and total |
| **Printing, something off** | Same | Bottom line inverted with only what's abnormal |
| **Done** | Real print time in the header | Layers, filament, **how far off Cura's estimate was**, stalls and CPU headroom, "click: print again" |
| Paused / error | The reason, big | What to click next |

### Smart time left
Cura's estimate is often well off on this printer (the plaque: Cura said 0:42). The firmware reads `;TIME_ELAPSED:` at each layer and compares it with the real clock. Time left = Cura's remaining time × (real elapsed ÷ Cura elapsed), which corrects itself within a few layers. The learned ratio is saved, so the **confirm screen** can say "Cura 0:42, real ~1:24" before you start. Estimate: 600 bytes.

### Confirm screen
When you pick a file, the firmware reads the first few hundred bytes of Cura's header and shows the estimated (and corrected) time, filament length, layer height, layer count and model size, with **PRINT** / cancel. Estimate: 600 bytes.

## 2. Menus

### Main menu, idle
1. **Print from SD** (first, where it belongs)
2. **Print again: <last file>** (one click)
3. **Preheat PLA 210/65** (matches your Cura profile; one item, no submenu)
4. **Filament ▸** Load (heat, push ~80 mm), Unload (heat, tip-form retract, pull out), Purge 50 mm
5. **Level corners** (your bed tramming)
6. **Move / Home ▸**
7. **Settings ▸** temperatures, Z babystep, Linear Advance K, Store settings, Restore defaults
8. **Maintenance ▸** Park for nozzle swap (heat to 240, raise to Z 100, front centre), Autotune nozzle PID, Autotune bed PID, E-steps 100 mm test, Motors off
9. **About ▸** (below)

### Main menu, printing
**Tune** (speed, flow, nozzle, bed, fan, **babystep Z with running total**, **Linear Advance K**), **Pause**, **Stop** (with confirm). While paused: **Park**, **Filament ▸ Unload / Load / Purge**, **Resume**. That's a cheap filament swap built from custom menu G-code, not the 7 KB pause feature. Estimate for all custom items: 800 bytes.

### Removed
Only typing PID numbers on the knob (autotune stays, and `M301`/`M304` still set them) and the ABS preset. **Kept on the printer:** the Advanced Settings editors for velocity, acceleration, jerk and steps/mm, preheat-preset editing, home offsets, Initialize EEPROM and Tune → Advance K. They move under Settings ▸ Advanced so the top level stays short.

### Preheat
Keep **one: PLA at 210/65**, the same values as your profile, as a direct main-menu item. ABS goes (open frame). If you print PETG, add **PETG 235/80** as a second item (about 280 bytes). There's also "Nozzle only 210" inside Filament, for loading without heating the bed.

## 3. About, for every kind of user

**Decided: one scrolling About page, no sub-pages** (mockup: `about-single-page.png`). It's built from plain menu text rows, so it costs far less than five custom pages. About 13 lines, top to bottom: firmware name and Marlin version; build commit and date; board, MCU and bootloader; drivers and baud; steps/mm; Linear Advance K and bed PID; EEPROM layout and load status; uptime and last reset cause; free RAM; USB host activity; last print (name, real time, result); last print's stalls and CPU moves/s. The page tables below list what goes into it.

![About, one scrolling page](about-single-page.png)


| Page | For | Shows |
|---|---|---|
| **Firmware** | Everyone | Fork name and Marlin version, **git commit and build date**, enabled features (LA K, bed PID), EEPROM layout version and whether it loaded cleanly |
| **Hardware** | Upgrading | Board V1.1.5 Silent, ATmega1284P 16 MHz, Optiboot 115200, TMC2208 standalone ×4, steps/mm, thermistor types |
| **Health** | Maintenance | Uptime, **why the board last reset** (power, reset button, brown-out, watchdog), free RAM, flash used, heater duty (bed and nozzle PWM %), **USB host activity** |
| **Calibration** | Tuning | E-steps, K, nozzle and bed PID, babystep total, acceleration and junction deviation |
| **Last print** | Diagnosis | Name, result, real time vs Cura, the planner stats (stalls, slowdowns, CPU moves/s) |
| **Usage** *(only with PRINTCOUNTER)* | Maintenance | Prints (completed/total), hours, filament used, and **service reminders** ("lubricate rods every 200 h") |

Estimate: 1.8 KB for the first five pages.

### The USB serial port question
The printer **can't know the port name** on your computer. `/dev/cu.usbserial-120` is created by macOS for the board's CH340 USB chip; the ATmega only sees bytes arriving on its serial line, and can't even tell whether a cable is plugged in. What it can show:
- **"USB host: active 2s ago"** or **"no host"**, from when the last command arrived (hosts like OctoPrint poll every few seconds), plus the baud rate. Estimate: 100 bytes.
- A fixed hint: "Mac: /dev/cu.usbserial-*".
- An important warning for the host/server persona: **opening the serial port resets the board** (the DTR auto-reset that flashing relies on). If a host connects mid-print, the print dies. The Host page and the docs should say so.

## 4. Progress and feedback everywhere it helps

| Where | What |
|---|---|
| Heating (print start, preheat, filament load) | Bars to target and "ready in ~mm:ss" |
| Printing | Full-width bar, layer x/y, smart time left |
| PID autotune | "Cycle 3/8" with a bar, instead of a frozen screen |
| Level corners | "Corner 2/4" |
| Cooling after a print | **"Bed 49° — safe to remove ~3 min"**, then a chime at 35 °C (PLA releases from glass best when cool) |
| Settings stored / restored | A two-second confirmation on the status line |
| Chimes | Heating done, print done, needs attention (different tones; this is why `SPEAKER` stays) |

Estimate: 500 bytes beyond the status screen itself.

## 5. More ideas, with cost against value

| Idea | Value | Flash |
|---|---|---|
| First-layer helper: during layer 1 the bottom line says "double-click: babystep", and the babystep total shows live; after layer 1, offer to save it | High for minis | ~200 (estimate) |
| Live stall indicator during a print (only if the planner starves) | Medium | ~50 (estimate) |
| Last print summary kept across power-off (in EEPROM) | Medium | ~200 (estimate) |
| `M115` and About point to this fork (name and repo URL) so hosts and future-you know what's flashed | Medium | ~20 (estimate) |
| PRINTCOUNTER with service reminders | Medium | 2,686 (measured) |
| Full pause/filament change | Low here (the custom items cover it) | ~7,000 (measured) |
| Sort SD files newest first (already on) and remember the last folder | Already there | 0 |

## Flash budget

| | Bytes |
|---|---|
| Free now | 2,292 |
| Reclaim (stock Info, PID edit, ABS; editors kept) | +4,550 (measured) |
| **Available** | **~6,840** |
| New home screen (5 states, big digits) minus the stock one | ~+500 (estimate: ~3.7 KB new, 3.2 KB removed) |
| Smart time left + layer tracking | ~600 |
| Confirm screen with Cura metadata | ~600 |
| About (5 pages) + USB activity | ~1,900 |
| Custom menus (filament, maintenance, print again) | ~800 |
| Progress, chimes, cooling helper | ~500 |
| First-layer helper, stall indicator, last print saved, M115 | ~470 |
| **Total planned** | **~5,400** |
| **Left** | **~1,450**: enough margin for estimates being off, but **no room for PRINTCOUNTER** (2.7 KB) unless the capabilities report goes (no host) and something else small does too |

## Progress (measured)

| Step | Flash after | Change | Estimate was |
|---|---|---|---|
| Start | 127,756 | | |
| 1. Reclaim (Info menu, PID typing, ABS; PLA 210/65, fan off) | 123,202 | -4,554 | -4,550 |
| 2. New home screen + Cura job info | 125,818 | +2,616 | ~+1,100 |
| Debug: `M9001` job-info dump (plus a host test, no flash) | 126,382 | +564 | |
| 3. Confirm screen with Cura header | 128,084 | +1,702 | ~600 |
| 3. Print again | 128,356 | +272 | |
| 4. About, one scrolling page; `M115` names the fork and commit | 129,750 | +1,394 | ~1,900 (5 pages) |
| 5. Filament + Maintenance menus; host-only extras off to fit | 129,740 | -10 | ~800 |
| 5. Chimes, first-layer hint | 129,880 | +140 | |
| Review fixes (incl. print job autostart off) | 129,844 | -36 | |
| `M115` restored with fork name and commit; shorter debug labels | 130,036 | +192 | |
| `M9001` removed (the Mac host test covers it) | 129,550 | -486 | |

| Boundary fix: cap at 129,024 (0x1F800), `EEPROM_CHITCHAT` off | 128,866 | -684 | |

**158 bytes are left, under a limit of 129,024** (not 130,048: see CHANGES.md, Bootloader boundary; the 129,550-byte build made the USB bootloader unreachable). An independent review before flashing found and we fixed: a duplicate "Print from SD" item, the Filament/Maintenance scripts being offered while a print is paused, an `M109` in a script starting a print job nothing ended, host prints showing stale data, three small buffer overruns, and `M115` not existing at all once `CAPABILITIES_REPORT` was off. Estimates ran 2-3x low for anything that formats text. To fit phase 5, host-only options went off: `HOST_KEEPALIVE_FEATURE` (380), `AUTO_REPORT_TEMPERATURES` (226) and `EXTENDED_CAPABILITIES_REPORT` (basic `M115` stays). A host still works; it polls temperatures. `M9001` (562) and later `EEPROM_CHITCHAT` (676) were removed too, the latter to fit below 0x1F800.

**Not built:**
- "Safe to remove" cooling countdown, and progress for autotune and corner levelling: no flash left.
- Park and Filament items **while a print is paused**: deliberately left out. Without Marlin's pause feature (~7 KB) nothing restores the exact position and extruder state before the print resumes, so the first move after resuming could drag the nozzle over the print at the wrong height.

How to debug all of this: [DEBUGGING.md](DEBUGGING.md).

## Order of work

Each phase is its own commit and its own flash, tested on the printer before the next.

0. **Flash the current build** (planner stats, bed PID), so later builds are compared with a known base.
1. **Reclaim** (configuration only): drop the stock Info menu, PID number editing and ABS; set preheat to PLA 210/65. All other on-device editors stay. Low risk.
2. **Home screen**: the five states, big digits, exception rules, Cura layer tracking and smart time left. This is the biggest piece.
3. **Confirm screen** with Cura metadata, plus "Print again" in the main menu.
4. **About**: one scrolling page (no sub-pages) and USB host activity; fork name in `M115`.
5. **Menu restructure**: Filament, Maintenance, paused-print items, progress for autotune and tramming, chimes, cooling helper, first-layer helper.
6. **Optional**: PRINTCOUNTER with service reminders, only if the earlier phases come in under estimate or the capabilities report goes.

**Testing each phase:**
- Build and record flash and RAM.
- Use the planner stats (`Lcd` ms in the end-of-print line) to check the new screen isn't heavier to draw than the old one.
- Check on the printer.
- Optional: Marlin's desktop simulator (MarlinSimUI) shows the real LCD in a window, so screens can be checked without flashing. It needs `brew install sdl2 sdl2_net glm` and a download, which you'd run. Worth it from phase 2 on.

## Decided
- **Keep the on-device settings editors** (velocity, acceleration, jerk, steps/mm, home offsets, preheat presets, Initialize EEPROM, Tune → Advance K): no `SLIM_LCD_MENUS`.
- **Drop typing PID numbers on the knob**: autotune is enough (`M301`/`M304` still set them).

## Questions for you
1. Do you print PETG (or anything besides PLA)? That decides the second preheat item.
2. Do you plan to run a host (OctoPrint or similar) on this printer? That decides whether to keep the capabilities report (1.2 KB).
3. PRINTCOUNTER with service reminders: worth giving up the capabilities report (and so host auto-detection) for? Otherwise it doesn't fit.
4. Anything in the mockups you'd lay out differently? The tooling makes changes cheap.

## Editing the mockups

```bash
cd tools/lcd_mockup
python3 font.py ../../Marlin/src/lcd/dogm/fontdata/fontdata_ISO10646_1.h
python3 screens.py && python3 sheet.py
```

`screens.py` holds the layouts; `big.py` holds the 8×13 digits; `lcd-mockups.png` is the contact sheet (copy it to `docs/ui/`).
