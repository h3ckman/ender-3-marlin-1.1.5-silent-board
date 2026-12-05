# Desktop simulator (MarlinSimUI)

Runs this firmware's exact configuration on the Mac, with the real 128×64 LCD, the knob, an SD card, heaters and motion simulated in a window. Use it to check screens and menus before flashing the printer.

## One-time setup

```bash
brew install gcc glm sdl2 sdl2_net
```

## Build and run

From the repo root:

```bash
PLATFORMIO_BUILD_FLAGS="-DMOTHERBOARD=BOARD_SIMULATED -D_Alignof=__alignof__" pio run -e simulator_macos_release
```

```bash
.pio/build/simulator_macos_release/MarlinSimulator
```

- `-DMOTHERBOARD=BOARD_SIMULATED` swaps only the board; every other setting comes from `Marlin/Configuration*.h`, as for the printer.
- `-D_Alignof=__alignof__` works around Homebrew GCC 14 not understanding the macOS 15 SDK headers.
- Simulator-only tweaks live in one block at the end of `Configuration_adv.h` (`MOTHERBOARD == BOARD_SIMULATED`): no `SPEAKER`, because the simulator has no `tone()`. They never affect the printer build.

## What it caught already

The first simulator build failed to link: `SHOW_PROGRESS_PERCENT` and `SHOW_ELAPSED_TIME` called drawing functions that only the old status screen provided. The printer's link-time optimisation had silently dropped that dead code. Both options are now off, since the new status screen shows progress and time itself.
