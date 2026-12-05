# Firmware overhaul, round 2: plan

Goal: a better printer for small detailed prints. That means more useful features, better motion, a cleaner UI, and room to grow, **without ever risking the USB bootloader again**.

All numbers below are measured builds of the current firmware (128,866 bytes) unless marked *estimate*. My estimates for new code have run 2–3× low, so treat them as floors.

## Ground rules

1. **Bootloader-safe, always.** Firmware ≤ **129,024 bytes** (ends below 0x1F800). Every hex writes `jmp 0x1FC00` into the gap (`boot-pad.py`), and nothing is ever written at 0x1FC00 or above. The build fails rather than cross the line.
2. **Measure, then decide.** Each change is built and sized before it's kept.
3. **One phase, one commit, one flash, one test.** A host test where the logic allows it, an independent review before anything risky goes onto the printer, and the recovery image kept current.

## Where the 128,866 bytes go

| Block | Bytes |
|---|---|
| Marlin's menus (every `menu_*` screen and edit item) | 24,245 |
| Planner + stepper interrupt | 19,417 |
| G-code dispatch and handlers | 19,331 |
| Other UI core, buzzer, encoder | 10,000 |
| SD card / FAT | 7,976 |
| Fonts + display driver | 5,880 |
| Temperature + PID | 4,973 |
| EEPROM settings | 4,080 |
| New status screen, About, confirm | 2,749 |
| Text formatting (`printf`) | 2,682 |
| Planner stats | 1,240 |
| Cura job info | 1,136 |
| Everything else | 26,163 |

## What each option costs or saves (measured)

| Change | Flash | RAM | Notes |
|---|---|---|---|
| Linear Advance compiled out | **−4,180** | −185 | You run `M900 K0`, so it does nothing today. Also makes the stepper interrupt lighter. |
| Host extras off (`HOST_ACTION_COMMANDS`, prompts, notifications) | **−1,080** | | Only used by OctoPrint-style hosts |
| Faster G-code parser off | −250 | | Not worth it: parsing gets slower |
| Planner queue 16 → 32 moves | 0 | **+1,143** | More look-ahead and more buffer against stalls; RAM is plentiful (10.8 KB free) |
| Cancel objects (`M486`) | +1,336 | | Cancel one failed mini on a plate and keep printing the rest |
| Print counter + service reminders | +1,772 | | Prints, hours, filament; "lubricate rods every 200 h" |
| Full pause / park / filament change | **+5,792** | | Safe mid-print filament swap and colour change |
| Power-loss recovery | — | | Needs the SD card writable (it's read-only now) |
| Reclaim the empty 1 KB below Optiboot (fuse change, with the USBasp) | **+1,024 limit** | | See phase A0 |

## Three ways forward

| | **A. Lean Marlin on this board** | **B. Klipper on this board + a small computer** | **C. 32-bit board + Marlin** |
|---|---|---|---|
| Cost | $0 | ~$15–80 for a computer (Raspberry Pi Zero 2 W to Pi 5), or an old Mac/PC | ~$35 (Creality 4.2.7) |
| Prints from the printer's SD slot, no computer needed | ✅ | ❌ (files live on the computer; Cura uploads over the network) | ✅ |
| Flash / CPU headroom | Tight; hard work to free | **None needed on the printer** (the printer chip only times the steps) | Huge (2–4× flash, 72 MHz 32-bit) |
| Motion quality | Same as today | **Best**: pressure advance with smoothing, input shaping, fast planning | Better (headroom for input shaping and smoother planning) |
| Keeps today's screens and menus | ✅ | ❌ (Klipper's display menus are configured in text files instead) | ✅ (ported) |
| Firmware updates | USB (bootloader-safe now) | The printer chip rarely changes; everything else is config files | SD card file, no bootloader risk |
| Effort / risk | Medium–high (big code rewrites on a full chip) | Medium (new ecosystem, one-time setup) | Low–medium (port and retest) |

### On rewriting in another language

On an 8-bit AVR, C/C++ compiled by GCC is already the most compact option. Rust's AVR support produces larger code and has no 3D-printer firmware to build on, so a rewrite would mean writing a motion planner from scratch with no size gain. The "different stack" that genuinely changes things is **Klipper** (path B). It moves all the heavy work (planning, kinematics, pressure advance, the UI logic) to a small computer. The printer's chip runs a tiny C program (*estimate*: 20–30 KB, flashed through the same bootloader) that only times steps and reads sensors. Every limit we've fought today stops mattering.

## Path A in detail (stay on Marlin, this board)

**A0. Recovery, plus 1 KB back (when the USBasp arrives).**
- Recover with `docs/RECOVERY-ISP.md`.
- *Optional:* change the boot-size fuse from 2 KB to 1 KB (BOOTSZ 10 → 11, high fuse `0xDC` → `0xDE`). Optiboot already lives in the top 1 KB, so it keeps working. Resets then start exactly at Optiboot, the empty gap disappears, and the firmware limit becomes 130,048 bytes.
- This is a one-byte fuse write, only with the programmer attached, after reading the current fuses. If anything looks off, we don't do it.

**A1. Quick flash recovery** (settings only, measured): Linear Advance out (−4,180) and host extras out (−1,080). That takes free space from 158 bytes to **about 5.4 KB**, or 6.4 KB with A0. Both are reversible with one line each.

**A2. Motion headroom:**
- **Planner queue to 32 moves** (RAM only). Look-ahead matters most for dense detail.
- **Then tune from data.** The stats from your next prints (`Stv…`, `Cap…`) decide whether to change `MIN_SEGMENT_TIME` and `SLOWDOWN`, or make LCD redraws calmer while printing.
- *Estimate:* a few hundred bytes for any code changes.

**A3. A new menu engine (the big rewrite):**
- **Why it's big:** Marlin builds every menu line from macros, so each line becomes its own block of code, and that's 24 KB here.
- **The replacement:** a table-driven engine, where each menu is a list in flash memory (label, type, target value, min/max/step, action) and one shared routine draws them and edits values.
- *Estimate:* menus shrink to roughly 10–12 KB, **freeing 12+ KB**.
- **The UX payoff:** one consistent look everywhere, the order we choose, units on every value, and breadcrumbs.
- **Risk:** high, because menus touch everything. So it goes menu by menu (Settings, then Motion, then Tune), and each step is flashable on its own. The SD file browser stays Marlin's.

**A4. Features, best for minis first:**
1. **Cancel objects** (+1,336). Needs Cura to label objects; there's a post-processing script for `M486`.
2. **Real pause / filament change** (+5,792). Park, swap filament, resume at exactly the right spot. Needs A3, or A1 plus dropping something else.
3. **Print counter + service reminders** (+1,772).
4. **The deferred UI bits:** cooling countdown with a "safe to remove" chime, autotune "cycle 3/8", corner-levelling "2/4". *Estimate:* ~1 KB.
5. **Knob = live Z on the first layer:** during layer 1, turning the knob on the print screen adjusts Z, then reverts to speed. *Estimate:* ~200 bytes.

**A5. Better testing:**
- **Marlin's desktop simulator** (needs `brew install sdl2 sdl2_net glm`) shows the real LCD on the Mac, so screens get checked before flashing.
- **A size report per feature** on every build.
- **The existing host tests.**

**Path A budget:** 158 now, +5,260 from A1, +1,024 from A0 = ~6.4 KB. That covers cancel objects, the print counter and the UI bits (~4.1 KB). Pause/filament change needs A3.

## Path B in detail (Klipper)

- **Printer chip:** Klipper's small program built for the ATmega1284P at 16 MHz, flashed with the same avrdude/Optiboot, well under the 0x1F800 limit.
- **Computer:** Klipper + Moonraker + Mainsail or Fluidd (web UI), on a Raspberry Pi or any always-on Mac or Linux box connected over USB. Remember the USB back-power quirk: tape the 5 V pin.
- **Display:** Klipper drives this ST7920 LCD and knob, with menus defined in its config file. Some of today's ideas (big time-left, Cura layers) come back as display templates.
- **What you gain:**
  - Pressure advance that's practical on a Bowden (with smoothing).
  - Input shaping (an accelerometer is optional, for tuning).
  - Accurate time estimates.
  - Macros for filament change, park, purge and the like, as text instead of firmware.
  - Remote control, webcam, print history.
- **What you lose:** printing from the printer's own SD slot, and today's custom Marlin UI code.

## Path C in detail (32-bit board)

- **Creality 4.2.7** (STM32F103 or GD32), a drop-in replacement on the Ender 3 Pro, with silent TMC2225 drivers. You flash it by copying a file to the SD card.
- **Port today's work:** the SD fix, planner stats, status screen, Cura job info, About and menus are standard Marlin code and should carry over with a new configuration and retesting.
- **All the flash limits go away,** so A4 can be done without A3.

## Recommendation

1. **Do now, whichever path:** A0 recovery, A1 (−5.3 KB, low risk) and A2's 32-move queue. That fixes today's squeeze and gives the stats room to show whether motion needs more.
2. **Then pick the strategy:**
   - **Want the printer standalone (LCD + SD) and to keep today's UI:** **C** is the efficient choice ($35, limits gone). **A3** only if you'd rather not buy hardware, but it's a big, risky rewrite on a full chip.
   - **Open to a small computer next to the printer:** **B** gives the biggest quality jump for minis and ends firmware size worries for good.

## Questions for you

1. Would a small always-on computer (Raspberry Pi or similar) next to the printer be OK, or does it need to stay standalone?
2. Is a $35 board swap acceptable?
3. Which features matter most: cancel objects, filament change, print counter, the UI extras?
4. Do you ever run more than one mini per plate? That decides how much cancel objects is worth.
