# Desktop simulator (MarlinSimUI)

Runs this firmware's exact configuration on the Mac, with the real 128×64 LCD, the knob, an SD card, heaters and motion simulated in a window. Use it to check screens and menus before flashing the printer.

## One-time setup

```bash
brew install gcc glm sdl2 sdl2_net
```

## Build and run

From the repo root:

```bash
PLATFORMIO_BUILD_DIR=.pio/simbuild PLATFORMIO_BUILD_FLAGS="-DMOTHERBOARD=BOARD_SIMULATED -D_Alignof=__alignof__" pio run -e simulator_macos_release
```

```bash
.pio/simbuild/simulator_macos_release/MarlinSimulator
```

- `PLATFORMIO_BUILD_DIR=.pio/simbuild` keeps the simulator apart from the printer build. Without it, building one deletes the other: PlatformIO cleans every build when the build flags change.

- `-DMOTHERBOARD=BOARD_SIMULATED` swaps only the board; every other setting comes from `Marlin/Configuration*.h`, as for the printer.
- `-D_Alignof=__alignof__` works around Homebrew GCC 14 not understanding the macOS 15 SDK headers.
- Simulator-only tweaks live in one block at the end of `Configuration_adv.h` (`MOTHERBOARD == BOARD_SIMULATED`): no `SPEAKER`, because the simulator has no `tone()`. They never affect the printer build.

## Checking round 2

Type commands into the simulator's serial window.

| Screen | How to get there | Look for |
|---|---|---|
| Splash | Start the simulator | "2.1.3" in big digits and the build commit, for 2.5 s |
| Idle | Wait | Nozzle and bed icons with big temperatures |
| Heating | `M104 S210`, `M140 S60` | "ready in", sparkline rising toward the dotted target, bed bar |
| Autotune | `M303 E0 S210 C5` | AUTOTUNE NOZZLE, cycle n/5, progress bar, sparkline oscillating around the target |
| Printing | Print a Cura file from the simulated SD card | Progress bar, time left, layer and Z icons, sparkline; on layer 1 an inverted "knob sets Z" line. Turn the knob: it shows +0.01 per detent |
| Alerts | `M220 S150` during a print | Inverted line with the warning icon |
| Done | Let the print finish | Name, layers, filament, cooling bar, "safe in ~N min" |
| Table menus, step 1 | Configuration → Advanced Settings → Max Speed, Acceleration, Steps/mm | Same items and values as before; click one, turn, click: the value changes and stays |
| Table menus, step 3 | Configuration; Configuration → Advanced Settings; Motion; Motion → Move Axis | Same items as before. Maintenance, Load Settings and Restore Defaults disappear while printing (`M75`), Steps/mm too; Initialize EEPROM asks first; Auto Home and Disable Steppers work; Move X/Y/Z/Extruder open their distance menus |
| Table menus, step 2 | Main → Temperature; Main → Tune (during a print); Configuration → Preheat PLA Conf; Advanced Settings → Temperature, Filament | Nozzle/bed/fan edits take effect (status screen follows); Cooldown appears only while heating; Preheat PLA opens its submenu and heats; preset edits stick after Store Settings; Filament: diameter appears only with "E in mm^3" on; Autotune rows start M303 |
| Halt | `M112` | HALTED screen with the warning icon, "M112 Shutdown" and "Power-cycle to restart."; the simulator has no speaker, so no alarm |

## What it caught already

The first simulator build failed to link: `SHOW_PROGRESS_PERCENT` and `SHOW_ELAPSED_TIME` called drawing functions that only the old status screen provided. The printer's link-time optimisation had silently dropped that dead code. Both options are now off, since the new status screen shows progress and time itself.
