# Recovering the board with a USBasp (ISP)

**Done 2026-12-09.** Fuses read L `0xD6`, H `0xDC`, E `0xFD`, lock `0xFF` (the diagnosis held: BOOTSZ = 2 KB at 0x1F800). Backups: `backup/bricked-2026-12-05.hex`, `backup/eeprom-before-isp.hex`. Wrote `firmware/ender3pro-v115-marlin2.1.3-isp-full.hex` (122,572 bytes, verified) and **H = `0xDE`** (1 KB boot section at 0x1FC00, Optiboot's own address). USB bootloader then answered (`avrdude -c arduino`), and a print ran normally. Notes from the day: avrdude in Claude's sandbox can't open USB devices, so the avrdude and serial commands ran in Alex's terminal; the USBasp clone's "cannot set sck period" warning is harmless. The screen lighting up when the USBasp is plugged in shows the adapter is the right way round.

## What happened (2026-12-05)

On this Creality V1.1.5 board the chip's **boot section starts at 0x1F800**: Optiboot sits in its top 1 KB (0x1FC00) and the 1 KB below is empty. After any reset the chip starts executing at 0x1F800 and slides into Optiboot.

The build limit was 130,048 bytes, which assumes the boot section starts at 0x1FC00. The 129,550-byte LCD overhaul build therefore put the end of a text-formatting function at 0x1F800. Every reset then ran that code instead of the bootloader: a garbage stack pointer, a random return, sometimes Marlin started, sometimes it hung with a blank blue screen, and Optiboot never answered over USB.

**The hardware is fine.** USB can't fix it because every reset goes into the bad code first, so the chip has to be written directly through its 6-pin ISP header. The build is now capped at 129,024 bytes and every hex writes `jmp 0x1FC00` plus blank bytes into 0x1F800–0x1FBFF (`buildroot/share/PlatformIO/scripts/boot-pad.py`), so this can't happen again.

**Until it's recovered:** if the screen is blank, switch the printer off. The chip is running garbage with no thermal protection. If the normal UI shows, Marlin is running properly.

### Using the printer before the ISP fix

Whether a power-up reaches Marlin depends on leftover register and RAM contents. Powering up from the printer's supply has been failing, while powering up over USB has worked:

1. Quit Cura (its USB printing opens the port, which restarts the board). Printer power **off**.
2. Plug USB into the Mac and watch the screen. If it stays blank, unplug, wait 5 s, plug in again. Repeat until the normal UI shows.
3. Switch the printer **on**. The board keeps running; this doesn't restart it.
4. Unplug USB. Tested 2026-12-05: this doesn't restart it either.
5. Print from SD, staying within earshot. If the screen ever goes blank, switch the printer off.

## What you need

- A **USBasp** programmer with a **10-pin to 6-pin adapter**
- Your Mac, with avrdude (already installed)

## Wiring

1. **Unplug the printer from the wall** (not just the switch: the power supply's mains terminals sit near the board), unplug its USB cable from the Mac, and **take the SD card out**. Only the USBasp powers the board during programming, and the SD slot shares the programming pins (SPI).
2. **Open the electronics case** (the box on the right under the bed). The cover's fan is wired to the board: lift it gently and let it hang.
3. Find the **6-pin ISP header**: 2 rows of 3 bare pins at the board's edge, **between the EXP1 socket (the LCD's rainbow cable) and the mini-USB port**, labelled `ISP` next to `R26` (checked on this board, 2026-12-09). **Not** the 10-pin shrouded sockets: one of them is the LCD's, and the USBasp's 10-pin cable fits it but must never go there.
4. **Find pin 1 before plugging in.** Look for a triangle, dot, `1` or square pad at one corner of the header; a straight-down close-up with the flash on helps. If there's no mark, use a multimeter on continuity (printer unplugged): one probe on the USB port's metal shell, then touch the 4 corner pins. The one that beeps is **pin 6 (GND)**, and **pin 1 is the diagonally opposite corner**. If reversed, ISP usually just fails to find the chip, but check anyway.
5. Connect: USBasp → 10-pin cable → the adapter's 10-pin box (the cable's key fits one way) → the adapter's 6-pin socket onto the board header. **Pin 1 matters:** the adapter's MISO pin goes on the board's pin 1, marked with a small triangle, a "1", or a square solder pad. The adapter's labelled row (VCC, MOSI, GND) is pins 2, 4, 6. The standard 6-pin layout:

   | Pin | Signal | Pin | Signal |
   |---|---|---|---|
   | 1 | MISO | 2 | 5V |
   | 3 | SCK | 4 | MOSI |
   | 5 | RESET | 6 | GND |

6. Set the USBasp's power jumper (the 3-pin one marked 3.3V / 5V next to U2) to **5V**. Leave JP2 and JP3 open; JP3 is the slow-clock jumper, and `-B 32` does the same in software.
7. Plug the USBasp into the Mac. Its power LED lights, and the printer's screen may light up from the USBasp's 5 V; that's normal.

## Recovery (three commands)

Run from the repo folder; Claude runs them for you and checks each output before the next.

**A. Check and back up (read-only).** One command: the chip signature (expect `1E 97 05`), the fuses, and copies of the flash and the EEPROM (your saved settings) as they are now.

```bash
avrdude -c usbasp -p m1284p -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h -U lock:r:-:h -U flash:r:backup/bricked-2026-12-05.hex:i -U eeprom:r:backup/eeprom-before-isp.hex:i
```

- If the target doesn't answer: check pin 1, then add `-B 32` (slower clock).
- The high fuse should be `0xDC` (or `0xD4` with EESAVE): BOOTSZ = 10, a 2 KB boot section starting at 0x1F800, which confirms the diagnosis. Anything else: **stop** and look before writing.

**B. Write (erase, firmware, optional fuse; avrdude verifies each).** The full image is the fixed firmware, the jump at 0x1F800, and your original Optiboot (byte-for-byte the 2020 one). `-e` erases the whole chip first, which ISP writing requires; that also clears the saved settings unless EESAVE is on.

```bash
avrdude -c usbasp -p m1284p -e -U flash:w:firmware/ender3pro-v115-marlin2.1.3-isp-full.hex:i -U hfuse:w:0xDE:m
```

- `-U hfuse:w:0xDE:m` is the **optional** boot-size fuse change (BOOTSZ 10 → 11, 2 KB → 1 KB; use `0xD6` if A read `0xD4`). Optiboot already sits in the top 1 KB, so it works the same, and every reset then starts exactly at Optiboot, whatever the firmware puts below it. It also frees 1 KB (limit 129,024 → 130,048). Leave it off the command to skip it.
- Fallback image, exactly what ran from 2020 (bootloader included): `backup/ender3pro_backup_2020.hex`. Note that the 2020 firmware also ends inside 0x1F800–0x1F8BF; it booted fine for years, and with the fuse change it can't matter.

**C. Back on USB.** Disconnect the USBasp, put the SD card back, switch the printer on, then plug in USB. Claude then:

1. Checks the USB bootloader answers: `avrdude -p m1284p -c arduino -P /dev/cu.usbserial-2140 -b 115200` (port name may differ).
2. Restores settings over USB: `M502`, `M500`, bed PID autotune `M303 E-1 S65 C8 U1`, `M500`, then `M503` to compare with the expected values. Your calibrated values are built into the firmware, so `M502` brings them back.

Then you walk through the new screens and run a short SD print.

## Avoiding a related problem: USB back-powering

The USB cable can half-power this board while the printer is switched off. Unplug USB when you're not using it. If you power-cycle with USB plugged in, turn the printer on before plugging in USB, and unplug USB before switching it off. Or cover the 5V pin of the cable's printer end with tape: data still works.

## If this board runs Klipper

Klipper puts a small MCU program on this chip and the host (a Raspberry Pi) does the planning. Checked against Klipper's source on 2026-12-09:

- **Config:** `config/printer-creality-ender3-2018.cfg` is the one for this board family (Melzi-style Creality V1.1.x, atmega1284p; same pins as this Marlin build: X step PD7, hotend PD5/PA7, bed PD4/PA6, ST7920 LCD). **Not** `printer-creality-ender3pro-2020.cfg`, which is for the 32-bit 4.2.2 board. Adjust from this repo: E rotation distance from 97.40 steps/mm, the all-metal hotend's PID, the 500 mm/s² limits as a starting point.
- **Build:** `make menuconfig` → AVR, **atmega1284p**, **16 MHz**. The default serial baud is 250000; the Pi's `[mcu]` section must match.
- **Flash:** `make flash FLASH_DEVICE=/dev/serial/by-id/...` runs `avrdude -c arduino` with no `-b`, which means 115200: exactly this board's Optiboot (the config's comment mentions 57600 for other Melzi bootloaders; not ours).
- **Size and the boot section:** Klipper's AVR image is far smaller than Marlin, and with the fuse at `0xDE` resets always start at Optiboot, so the problem this doc fixed can't come back.
- **Going back to Marlin** is one USB flash of `firmware/ender3pro-v115-marlin2.1.3.hex` (keep this repo) or the 2020 image.
