# Firmware overhaul, round 2: lean Marlin on this board

**Decided (2026-12-05):**
- **Stay on the Creality V1.1.5 board** (ATmega1284P, 16 MHz, 16 KB RAM) **with Marlin.**
- **Linear Advance is compiled out:** K stayed 0 after testing, and it saves 4,180 bytes plus stepper-interrupt time.
- **Host support stays,** because OctoPrint may come later.
- **The USB bootloader must never be put at risk again.**

The goal is a better printer for small detailed prints: useful features, steadier motion, a cleaner UI, and room to grow.

All numbers are measured builds unless marked *estimate*. My estimates for new code have run 2–3× low, so treat them as floors.

## Ground rules

1. **Bootloader-safe, always.** Firmware ≤ **129,024 bytes**, ending below 0x1F800. Every hex writes `jmp 0x1FC00` into the gap (`boot-pad.py`), and nothing is ever written at 0x1FC00 or above. The build fails rather than cross the line. After the optional fuse change in phase 0, the limit becomes 130,048 and the rule moves with it.
2. **Measure, then decide.** Each change is built and sized before it's kept.
3. **One phase, one commit, one flash, one test.** A host test where the logic allows it, an independent review before anything risky goes onto the printer, and the recovery image (`firmware/…-isp-full.hex`) rebuilt with each release.

## Starting point

**124,684 bytes, 4,340 free** (build `97a9f43`, Linear Advance out). RAM: 5,406 of 16,384.

| Block | Bytes |
|---|---|
| Marlin's menus (every `menu_*` screen and edit item) | ~24,200 |
| Planner + stepper interrupt | ~15,200 (19,400 before LA came out) |
| G-code dispatch and handlers | ~19,300 |
| Other UI core, buzzer, encoder | ~10,000 |
| SD card / FAT | ~8,000 |
| Fonts + display driver | ~5,900 |
| Temperature + PID | ~5,000 |
| EEPROM settings | ~4,100 |
| New status screen, About, confirm | ~2,700 |
| Text formatting (`printf`) | ~2,700 |
| Planner stats + Cura job info | ~2,400 |

## Progress (measured)

| Step | Commit | Flash | Free | RAM | Notes |
|---|---|---|---|---|---|
| Start (LA out) | `97a9f43` | 124,684 | 4,340 | 5,406 | |
| 1. Planner queue 32 | `8190ae9` | 124,686 | 4,338 | 6,734 | +1,328 RAM (*est.* 1,143) |
| 2a. Status screen round 2 | `49f4b4c` | 127,768 | 1,256 | 6,934 | Icons, sparkline, splash, live Z, autotune progress, cooling countdown, sounds: +3,082 (*est.* ~1,950) |
| 2b. Halt screen + alarm | `065e13b` | 128,630 | **394** | 6,946 | +866 (*est.* ~500), after trimming 416 bytes from 2a/2b |
| 3. Host pack switch (off) | `ENDER_HOST_PACK` | 128,630 | 394 | 6,946 | Switched on: +1,494, doesn't fit even with the fuse |
| 4.1 Menu engine + Max speed, Acceleration, Steps/mm | `5217cac` | 126,902 | 2,122 | 6,930 | −1,732, engine included. The three menus were 2,866 bytes of code. |
| 4.2 Tune, Temperature, preset settings, Adv. Temperature, Filament | `e33ac16` | 124,346 | 4,678 | 6,930 | −2,552. New row types, hidden rows, copy-then-apply rows. |
| 4.3 Advanced Settings, Configuration, Motion, Move | `48168e59ee` | 122,054 | **6,970** | 6,930 | −2,288. G-code rows; confirm items as submenu rows. |

**Phase 4 result: −6,576 bytes** (12 menus converted). The engine is ~1,400 bytes and a row is 16; a converted menu lost ~60–70% of its code. **Main stays upstream code:** its SD/USB items are mostly runtime logic, and tables would save ~400 bytes on the most-used screen at the most risk. The SD file browser and the confirm screen also stay, as planned.

**Checked in the simulator (2026-12-05):** steps 4.1, 4.2 and 4.3; you clicked through all three and they work. `firmware/` and the ISP image hold build `1f3010f` (122,050 bytes). **Paused here at your request** before phase 3 (pack on), phase 5, or levelling progress.

Phase 2 cost **3,944 bytes against ~2,450 estimated** (1.6×). Not done from phase 2: levelling progress ("Corner 2/4"), for lack of flash. It waits for phase 4.

**What this means for the order:** with 394 bytes free, nothing else fits. The OctoPrint pack is a switch, off, measured at 1,494 bytes, and needs phase 4. **Phase 4 (the menu engine) is now the gate for everything else.**

**Checked on the Mac:** the firmware and the desktop simulator build, and the host test covers the live-Z conversion. **Not yet checked:** the new screens in the simulator window (you run it; see `docs/ui/SIMULATOR.md`) and on the printer (after ISP recovery).

## Phases

### 0. Recovery, and 1 KB back (when the USBasp arrives)
- **Recover** the board with `docs/RECOVERY-ISP.md`, writing `firmware/ender3pro-v115-marlin2.1.3-isp-full.hex`.
- **Optional: reclaim the empty 1 KB below Optiboot.** Change the boot-size fuse from 2 KB to 1 KB: BOOTSZ 10 → 11, high fuse `0xDC` → `0xDE`. Optiboot already lives in the top 1 KB, so it works the same, and resets then start exactly at it.
  - **Gain:** the limit becomes 130,048 (+1,024).
  - **Safety:** done only with the programmer attached, after reading the fuses, writing that one byte, and reading it back. If the current value isn't the expected `0xDC`/`0xD4`, we stop.

### 1. Motion headroom
- **Planner queue 16 → 32 moves:** +1,143 RAM, 0 flash. More look-ahead on dense detail and more buffer against stalls.
- **Then tune from data.** Read the stats line after a few real prints (`Stv… L… G… Slw… Cap…`):
  - **Stalls during LCD redraws:** calm the status-screen redraw while printing.
  - **Stalls during G-code processing, or lots of `Slw`:** adjust `DEFAULT_MINSEGMENTTIME` / `SLOWDOWN`.
  - **No stalls and `Cap` well above what the files need:** leave motion alone.
- *Estimate:* under 300 bytes of code changes.

### 2. Small, high-value features (fit without the big rewrite)

| Feature | Flash | For minis |
|---|---|---|
| **Knob = live Z on layer 1** | ~200 *est.* | Turning the knob on the print screen during the first layer adjusts Z (the squish), then goes back to speed |
| **Cooling countdown** | ~300 *est.* | Done screen: "bed 49° — safe in ~3 min", chime at 35 °C |
| **Autotune and levelling progress** | ~400 *est.* | "Cycle 3/8", "Corner 2/4" instead of a frozen screen |

**Look and feel** (replaces the print counter, which isn't wanted). Every item gets a pixel mockup with `tools/lcd_mockup` before any code:

| Feature | Flash | What it does |
|---|---|---|
| **Icons** | ~250 *est.* | 8×8 pictograms for nozzle, bed, fan, clock and layer on the status screens, replacing the text labels. Cleaner, and frees characters for numbers. |
| **Temperature sparkline** | ~450 *est.*, 64 B RAM | A tiny graph of the last minute of nozzle temperature on the heating and printing screens. You can see the PID holding steady, or a fan kick, at a glance. |
| **Error screens that say what to do** | ~500 *est.* | Marlin's halt messages ("Thermal runaway", "MINTEMP", "Heating failed") become a full screen with the likely cause and the next step, e.g. "Nozzle didn't heat: check heater and thermistor wires, then power-cycle". Safety, and less guesswork at 2 a.m. |
| **Startup splash** | ~150 *est.* | One second of "ENDER-3 PRO" in big digits with the build commit, using the existing font (the old 3 s bitmap splash cost ~900). |
| **Event sounds** | ~100 *est.* | Distinct tones for first layer done, print done, and an error alarm that repeats until you click. |

**Deferred: cancel objects** (`M486`, +1,336). It cancels one failed mini on a multi-mini plate and keeps printing the rest. You usually print one at a time, so it waits until there's spare flash (after phase 4) or the habit changes.

### 3. OctoPrint-ready (only when you add it)

**Built as one switch, off:** `#define ENDER_HOST_PACK` in `Configuration.h` turns on what a host wants back:
- `HOST_KEEPALIVE_FEATURE` ("busy" pings during long waits)
- `AUTO_REPORT_TEMPERATURES` (`M155`)
- `EXTENDED_CAPABILITIES_REPORT`

**Measured: +1,494 bytes** (130,124 with round 2; *est.* ~700). That's over the limit even after the phase 0 fuse change (130,048), so **it needs phase 4.** Off, it costs nothing.

`HOST_ACTION_COMMANDS` and the host prompts are **still on**.

Also needed for a host:
- **Print timer:** OctoPrint's start/end scripts need `M75`/`M77`, because `PRINTJOB_TIMER_AUTOSTART` is off. Or turn it back on and add `M77` to the menu scripts that use `M109`.
- **Know this:** connecting OctoPrint restarts the printer (USB auto-reset). Never connect it while the printer is busy with an SD print.
- **Tape the USB 5 V pin** so the host can't half-power the board.

### 4. A new menu engine (the big one)
- **Why:** Marlin builds every menu line from macros, so each line becomes its own block of code: ~24 KB here (of which ~12 KB is the menu screens' own code; the rest is shared edit/draw code that stays).
- **The replacement:** a **table-driven engine**. Each menu is a list in flash (label, type, target value, min/max/step, unit, action), and one shared routine draws and edits all of them.
- *Estimate:* ~~freeing 12+ KB~~. **Measured after step 1: ~6–7 KB in total** (see Progress).
- **The UX payoff:** one consistent look, the order we choose, units on every value, and fewer levels. For example, Settings shows temperatures, Z offset and speeds on one page instead of three submenus.
- **How, to limit risk:** menu by menu, each step flashable on its own and checked in the desktop simulator first:
  1. Settings (the edit-heavy screens, where most of the bytes are)
  2. Motion
  3. Tune
  4. The rest

  The SD file browser and confirm screen stay as they are.
- **Risk: high.** Menus call into everything, and this is a full chip. That's why it comes after the cheap phases.

### 5. What the big rewrite unlocks
- **Real pause / filament change:** +5,792. Park, swap filament, resume at exactly the right spot and height, with the extruder state restored. Good for colour changes on bases and for runout recovery by hand.
- **Room for later ideas:** for example a per-file "last real print time" and a better Done screen.

### 6. Testing, throughout
- **Marlin's desktop simulator (MarlinSimUI):** the real LCD in a window on the Mac. Needs `brew install sdl2 sdl2_net glm`, which you'd run. Used from phase 2 on.
- **A size report on every build,** per feature and per block, plus the boundary check.
- **Host tests** for anything that parses or calculates: the Cura job info test exists; new ones for cancel-object bookkeeping and the cooling estimate.
- **An independent review** before each flash.

## Budget

| Step | Free after |
|---|---|
| After phases 1 and 2 (**measured**) | **394** |
| Phase 0 fuse (optional) | 1,418 |
| Phase 4 done (**measured**) | **6,970** |
| Phase 3: OctoPrint pack on (1,494, measured) | ~5,476 |
| Levelling progress (*est.* ~400) | ~5,000 |
| Optional: cancel objects (1,336) | ~3,700 |
| Phase 5: pause / filament change (5,792) | **doesn't fit** with the pack on |

Phase 5 now competes with the OctoPrint pack: pause/filament change (5,792) fits only if the pack stays off, or with the phase 0 fuse and little else.

Everything after phase 3 needs phase 4. If phase 4 frees less than estimated, phase 5 is the first thing to drop.

## Order

1. Phase 0 (recovery; the fuse if all is as expected) with the no-LA build.
2. Phase 1: 32-move queue, then a few prints for stats.
3. Phase 2 features, one or two at a time, by your priority.
4. Phase 3 when OctoPrint arrives.
5. Phase 4, then phase 5, if you want filament change.

## Questions

1. ~~OK with the fuse change in phase 0?~~ **Yes (2026-12-09):** it goes in the same avrdude write as the recovery image.

*Answered: usually one mini per plate, so cancel objects is deferred. Print counter not wanted; its space goes to look and feel. All phase 2 items were built, except levelling progress.*
