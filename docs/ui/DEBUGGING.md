# Debugging the LCD overhaul

How to find out why a screen shows what it shows, on the printer and on the Mac. (There was an `M9001` that dumped the screen's job info; it was removed for flash, because the Mac host test runs the same code on the same file.)

## Where each value comes from

| On screen | Source | Code |
|---|---|---|
| Which layout (idle / heating / printing / done) | Heater targets vs. temperatures, the print job timer, `JobInfo::show_done` | `status_screen_ender.cpp`, top of `draw_status_screen()` |
| File name | The file opened from the SD menu (or by `M23`), with Cura's `CE3PRO_` prefix and the extension removed | `JobInfo::set_name()` |
| Time left, layer x/y | Cura's comments in the file as the SD reader passes them: `;TIME:`, `;LAYER_COUNT:`, `;LAYER:n`, `;TIME_ELAPSED:` | `JobInfo::comment()`, `JobInfo::remaining()` |
| Confirm screen details | The first 2 KB of the picked file, read before printing | `CardReader::scanFileEntryComments()` |
| "real ~" on the confirm screen | The last finished print's real time ÷ Cura's estimate (includes heating, so it errs long; lost at power-off) | `JobInfo::last_ratio_pct` |
| Stalls, cpu moves/s | Planner stats | `planner_stats.cpp`, `M9000` |
| Bottom line while printing | In order: abnormal speed/flow/stalls (inverted) > a status message under 10 s old > layer 1: "knob sets Z" and the live-Z total > elapsed / ~expected total | `S_PRINTING` case |
| Sparkline | Nozzle temperature once a second while the status screen is showing (bed during a bed autotune) | `spark_sample()`, `sparkline()` |
| Autotune layout | `JobInfo::tune_*`, set by `PID_autotune()` while it runs | `TuneMark` in `temperature.cpp` |
| Live Z total | Babysteps added by the knob on layer 1 | `MarlinUI::update()` in `marlinui.cpp`, `JobInfo::z_adj_um()` |
| Halt screen advice | Which message Marlin halted with (compared by address with the language strings) | `ender_draw_kill_screen()` |

## On the printer

Open a serial monitor (close it again before flashing):

```bash
pio device monitor -p /dev/cu.usbserial-2140 -b 115200 --echo --eol LF
```

(The port name changes with the USB socket: `ls /dev/cu.usbserial*`.)

| Command | Shows |
|---|---|
| `M9000` | Planner stats: stalls and what caused them, CPU time per move |
| `M115` | Firmware version with the git commit it was built from (`Marlin 2.1.3 h3ckman <commit>`, "+" if built with uncommitted changes) |
| `M503` | All saved settings |
| `M117 hello` | Puts a message on the screen (it shows on the bottom line for 10 s while printing) |

## Symptoms

| You see | Likely cause | Check |
|---|---|---|
| Time left `-:--` | The file has no Cura comments (another slicer, or printing from a host over USB, which doesn't pass comments) | `grep -c TIME_ELAPSED file.gcode` (0 = no Cura comments) |
| Time left jumps early in a print | Normal for the first minute: until Cura's clock passes 60 s it uses Cura's estimate unscaled | The Mac host test shows the same on the file |
| No LAYER line | No `;LAYER_COUNT:` in the file | `grep LAYER_COUNT file.gcode` |
| Host print shows the idle screen | `PRINTJOB_TIMER_AUTOSTART` is off, so a host print is a "job" only if the host sends `M75` (and `M77` at the end). With `M75` it shows PRINTING, without a file name or time left | Add `M75`/`M77` to the host's start/end G-code |
| Confirm screen says "no Cura info" | The file's header isn't Cura's, or the picked entry no longer matches its short name (card changed, other folder) | Re-open the SD menu |
| "Print again" missing | Another file was picked and cancelled since, or the last print wasn't started from the menu | Expected |
| Heating screen during a print | A heater is more than 3 °C (nozzle) / 2 °C (bed) below its target before the first layer | `M105` |
| Done screen stays | It stays until the knob is clicked | Click |
| Knob changes speed on the first layer | The file has no Cura `;LAYER:` comments, so the layer is unknown | `grep -c ";LAYER:" file.gcode` |
| Halt screen says "Stopped" or a plain message | A halt other than the four heater errors (e.g. `M112`) | Serial log shows the reason |
| Alarm keeps beeping | It sounds until the knob is clicked; the printer stays halted | Click, then power-cycle |
| Sparkline flat or empty | Only sampled while the status screen shows; it restarts filling after time in menus | Expected |

## On the Mac (no printer needed)

The parsing and time-left maths run on the Mac against a real Cura file, using the same `job_info.cpp` the firmware uses:

```bash
tools/ui_tests/run_jobinfo_test.sh ~/Downloads/CE3PRO_grotes-plaque-7.gcode 1.9
```

`1.9` simulates a printer that takes 1.9× Cura's estimate. It prints the layer-by-layer time left against the truth, the header fields the confirm screen uses, and the learned ratio. On grotes-plaque-7 the worst error after Cura's first minute is 11 s.

Screen layouts are drawn pixel-for-pixel by `tools/lcd_mockup/` (see `UI-OVERHAUL-PLAN.md`).

## Going back

- **Stock status screen:** comment out `#define ENDER_STATUS_SCREEN` in `Marlin/Configuration_adv.h` and rebuild. The confirm screen, Print again and About go with it; the custom Filament/Maintenance menus stay.
- **Previous firmware:** the hex files in `firmware/` are committed with each release; check out an earlier commit's `firmware/` and flash it (see `FLASHING.md`).
