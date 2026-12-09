# Ender 3 Pro firmware (Marlin 2.1.3, V1.1.5 Silent board)

This is my personal Marlin build for **one specific printer**. It isn't a general-purpose config. If you have a similar Ender 3 Pro, the [CrealityV1 example config](https://github.com/MarlinFirmware/Configurations/tree/2.1.3/config/examples/Creality/Ender-3%20Pro/CrealityV1) is the better starting point.

## The printer

| Part | What's fitted |
|---|---|
| Printer | Creality Ender 3 Pro |
| Mainboard | Creality **V1.1.5 Silent**: ATmega1284P, TMC2208 drivers soldered on and running standalone (always stealthChop, no UART) |
| Bootloader | **Optiboot, 115200 baud** (confirmed: FW 4.5, signature `1E 97 05`). Fuses L `0xD6`, H `0xDE` (1 KB boot section since 2026-12-09), E `0xFD` |
| Display | Stock 12864 LCD with a knob |
| Hotend | All-metal, 0.4 mm brass nozzle |
| Extruder | Metal Bowden extruder, Capricorn tubing |
| Bed | Glass-like smooth surface, **manual leveling, no probe** |
| Cooling | Upgraded part fan |

## Why this exists

I print small, detailed models (D&D minis) at 0.12 mm layers in Cura and want sharp detail without blobs or zits. The firmware I built in 2020 (Marlin bugfix-1.1.x) was holding that back:

- **The extruder max feed rate was 25 mm/s**, which silently capped Cura's 40 mm/s retractions.
- **No Linear Advance.** `M900` returned "Unknown command", so pressure control relied on coasting in Cura.
- It was an old, unmaintained branch.

This build moves to Marlin **2.1.3** (the latest stable release) and keeps my calibrated values. Linear Advance was tried and is compiled out again.

## What changed from upstream

This repo is a fork of [MarlinFirmware/Marlin](https://github.com/MarlinFirmware/Marlin). Branch **`ender3pro-v115`** is the upstream `2.1.3` release tag, then the official `Creality/Ender-3 Pro/CrealityV1` example config, then my changes as separate commits. The main changes:

- **Drivers set to `TMC2208_STANDALONE`** on all axes; the example assumes A4988. Motor directions are unchanged. Marlin's Ender-5 Pro example uses the same Silent board and differs from the A4988 Ender-5 only in driver type. I confirmed the directions on the printer as well.
- **Linear Advance compiled out** (since 2026-12-05). Earlier builds had it on: the K test plates showed only a faint effect on this Bowden setup, and the first print at K 0.6 chewed its filament. Out, it saves 4 KB of flash and stepper-interrupt time. (The old TMC2208 sleep problem under LA, Marlin issue #16076, was fixed in 2.1.3 by PR #24533.)
- **Plans:** round 2 of the firmware work is in [docs/FIRMWARE-OVERHAUL-2.md](docs/FIRMWARE-OVERHAUL-2.md).
- **My calibrated values built in,** so `M502` restores them: E-steps 97.40, extruder max feed rate 50, retract acceleration 1000, and PID 29.84 / 1.96 / 55.47.
- **`EMERGENCY_PARSER` on**, so `M112` works even when the command queue is full.
- **Bed tramming menu on** (moves to the four corners for manual leveling).
- **`ARC_SUPPORT` off** to save flash; Cura doesn't emit arcs.
- **Left off on purpose:** mesh leveling (I level manually), firmware retraction (Cura handles it, and my retraction-tower plugin needs it off), S-curve, and input shaping (too heavy for an 8-bit CPU).
- **New LCD screens and menus:** a home screen per state (idle, heating, printing with Cura-corrected time left and layers, done), a print confirm screen with Cura's estimate, Print again, a one-page About, Filament and Maintenance menus, chimes. See [docs/ui/](docs/ui/UI-OVERHAUL-PLAN.md); debugging in [docs/ui/DEBUGGING.md](docs/ui/DEBUGGING.md).
- **Bed PID instead of on/off control** for a steady bed temperature (tune once with `M303 E-1 S65 C8 U1`). The power-on splash screens are off to make room.
- **Thermal runaway protection** stays on for the hotend and bed.
- **Source fix: the SD menu prints the file you picked.** Upstream Marlin opens the picked file by its hidden 8.3 short name. My card (written on a Mac) had three different files sharing one short name, so picking one printed another. This build opens the exact directory entry you picked instead.
- **Source addition: planner stats (`M9000`).** Counts every time the motion queue runs dry mid-print and what the main loop was doing at that moment (LCD redraw, SD read, G-code/planning). It also measures CPU time per move. The LCD shows a one-line summary after each print. Speed-up work on the firmware will be driven by these numbers. Details in [CHANGES.md](CHANGES.md).

The full tables with reasons, and the commit list, are in **[CHANGES.md](CHANGES.md)**.

## Repo layout

| Path | Contents |
|---|---|
| `firmware/` | Ready-to-flash `.hex` (USB) and `-isp-full.hex` (full chip incl. Optiboot, for an ISP programmer), plus checksums |
| `backup/` | Read from the printer before the first flash: my 2020 firmware. `_app.hex` is the rollback file; the full dump also includes the bootloader. |
| `Marlin/` | The Marlin 2.1.3 source. My config is in `Marlin/Configuration.h` and `Marlin/Configuration_adv.h`; the SD fix is in `Marlin/src/lcd/menu/menu_media.cpp` |
| `buildroot/`, `ini/`, `platformio.ini`, … | Upstream Marlin build files, unchanged |
| `tools/backup_tool.py` | Checks a flash dump and writes the application-only rollback file |
| [FLASHING.md](FLASHING.md) | Step-by-step: backup, flash, EEPROM reset, checks, LA tuning, rollback (macOS, zsh) |
| [CHANGES.md](CHANGES.md) | Every change from upstream with its reason, build sizes, and how to rebuild or rebase |

## Quick reference

Flash the main build (details and checks in [FLASHING.md](FLASHING.md)). The port name changes with the USB socket:

```bash
avrdude -v -p m1284p -c arduino -P /dev/cu.usbserial-120 -b 115200 -D -U flash:w:firmware/ender3pro-v115-marlin2.1.3.hex:i
```

Rebuild from source (needs PlatformIO), from the repo root:

```bash
pio run -e melzi_optiboot_optimized
```

Roll back to the 2020 firmware:

```bash
avrdude -v -p m1284p -c arduino -P /dev/cu.usbserial-120 -b 115200 -D -U flash:w:backup/ender3pro_backup_2020_app.hex:i
```

After any flash to a different Marlin version, reset the EEPROM: choose **Reset** on the LCD prompt, or send `M502` then `M500`.

**Build size:** the build uses 122,050 of **129,024** bytes of flash (6,974 free; Linear Advance compiled out) and 6,930 of 16,384 bytes of RAM. The limit is 129,024, not 130,048: on this board resets start at 0x1F800, and firmware must stay below it (see CHANGES.md, Bootloader boundary).

## Status

- **2026-12-04:**
  - Backed up the 2020 firmware and checked the backup.
  - Flashed the LA build and verified it by reading it back; the bootloader is intact.
  - EEPROM reset, and `M503` matches the expected values.
  - Motor directions, homing, heating and the 100 mm E-steps check all passed.
  - Found that the SD menu could print a different file than the one confirmed. Forked Marlin. The first fix attempt was flashed and didn't help.
  - `M20` showed the real cause: three files on the card share the short name `CE3PRO~4.GCO`. The fix that opens the picked directory entry is flashed (build in `firmware/`), and picking the grotes file now prints the grotes file. Confirmed on the printer.
- **2026-12-05:** flashed the build now in `firmware/` (planner stats with CPU timing, review fixes, bed PID; 127,756 bytes) and verified it by reading it back.
- **2026-12-05:** built the LCD overhaul (commit `3c92ca0`), reviewed independently and fixed, flashed and verified (129,550 bytes). It worked until a power cycle, then the screen stayed blank and the USB bootloader stopped answering: the build had reached 0x1F800, where this board starts after a reset. **The board needs an ISP flash to recover** ([docs/RECOVERY-ISP.md](docs/RECOVERY-ISP.md)); a USBasp is on order. The build is now capped below 0x1F800 and pads the gap with a jump to Optiboot.
- **2026-12-05 (not flashed; the board needs ISP recovery first):** round 2, [docs/FIRMWARE-OVERHAUL-2.md](docs/FIRMWARE-OVERHAUL-2.md). A 32-move planner queue; icons, a temperature sparkline, a splash, live Z on the first layer (the knob sets the squish), autotune progress, a cooling countdown on the Done screen, new sounds; a halt screen that says what to do, with an alarm until you click. Then phase 4: 12 menus moved to a table-driven engine (−6,576 bytes; Main, the file browser and the confirm screen stay upstream). Checked in the desktop simulator. Build `1f3010f` in `firmware/`, 122,050 bytes.
- **2026-12-09: recovered over ISP with a USBasp** ([docs/RECOVERY-ISP.md](docs/RECOVERY-ISP.md)). Backups first (flash and EEPROM, in `backup/`), then the full image: round 2 (`1f3010f`), the jump at 0x1F800, and the original Optiboot, verified. The **high fuse is now `0xDE`** (BOOTSZ 1 KB): every reset starts exactly at Optiboot, so no firmware size can block the bootloader again, and the flash limit is **130,048** bytes. The USB bootloader answers again, and the printer printed normally on round 2.
- **Marlin work paused (2026-12-09)** for the Klipper + Forge direction; see "If this board runs Klipper" in [docs/RECOVERY-ISP.md](docs/RECOVERY-ISP.md).
- **Still to do (if Marlin stays):**
  - Walk through each new screen (idle, preheat, a short SD print, done, About, the confirm screen, Filament, Maintenance).
  - Settings after the ISP erase: `python3 tools/gcode_send.py M115 M502 M500 M503` (the EEPROM is blank until saved; the built-in values are the calibrated ones). Optional bed autotune `M303 E-1 S65 C8 U1`, `M500`. Read the stats line on the LCD (or `M9000`).
  - A normal print at K = 0 to confirm the extruder runs reliably.
  - Tune K with `calibration/kfactor-raised.gcode`, Marlin's K-factor line test raised on a base plate (see FLASHING.md), then put `M900 K…` in Cura's start G-code and turn coasting off.
  - Optional: retune PID for the all-metal hotend with `M303 E0 S210 C8 U1`, then `M500`.
  - Cura profile: `cura/Alex Minis v3 0.12mm Ender 3 Pro.curaprofile` (text in `cura/profile_v3/`) and the start G-code in `cura/start-gcode.txt`. v3 = v2 with flow 95 %, retraction 5 mm (was 6.5) and min travel 1.5 mm (was 1.0): the Crusader jammed and chewed its filament on fine detail, most likely heat creep from long retractions on the all-metal hotend. It chewed through again on v4 (2026-12-05); v5 caps retractions at 10 per 5 mm of filament; v6 (2026-12-07) raises the cap to 15. See docs/CALIBRATION.md.
  - Zits on minis: filament and mechanics check, temperature tower, retraction test, then the v6 Cura profile. See [docs/CALIBRATION.md](docs/CALIBRATION.md).
  - Normal parts: `cura/Alex Normal v2 0.2mm Ender 3 Pro.curaprofile` (about 40 % faster than the minis profile on big parts; retraction cap 15) and the hotend flow test. See [docs/CURA-NORMAL-PROFILE.md](docs/CURA-NORMAL-PROFILE.md).

## Licence

Marlin is GPL-3.0 (see `LICENSE`), and this fork, including my changes, is under the same licence. Marlin's own README is at [MarlinFirmware/Marlin](https://github.com/MarlinFirmware/Marlin#readme).
