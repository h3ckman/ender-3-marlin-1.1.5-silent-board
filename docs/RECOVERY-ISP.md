# Recovering the board with a USBasp (ISP)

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

1. **Switch the printer off and unplug its USB cable from the Mac.** Only the USBasp should power the board during programming.
2. Find the **6-pin ISP header** (2 rows of 3 pins) next to the large square ATmega1284P chip on the mainboard. If you're not sure which one it is, send a photo of the board.
3. Connect the USBasp through the 10-to-6 adapter. **Pin 1 matters:** the cable's red stripe goes to pin 1, which the board marks with a small triangle, a "1", or a square solder pad. The standard 6-pin layout:

   | Pin | Signal | Pin | Signal |
   |---|---|---|---|
   | 1 | MISO | 2 | 5V |
   | 3 | SCK | 4 | MOSI |
   | 5 | RESET | 6 | GND |

4. If the USBasp has a power jumper (marked 5V/3.3V or JP1), set it to **5V**.
5. Plug the USBasp into the Mac.

## Recovery

Run these from the repo folder. Claude can run them for you.

**1. Does the programmer see the chip?** Expect `Device signature = 1E 97 05`:

```bash
avrdude -c usbasp -p m1284p
```

If it says the target doesn't answer, check pin 1 orientation, then retry with a slower clock: add `-B 32`.

**2. Read the fuses (read-only, for the record).** The high fuse should show BOOTSZ = 10: a 1024-word (2 KB) boot section starting at 0x1F800, which confirms the diagnosis. Expect `0xDC`, the Sanguino default, or `0xD4` if EESAVE is on. BOOTSZ = 11 (for example `0xDE`) would mean a 1 KB section at 0x1FC00 and a different cause. **Don't change any fuses.**

```bash
avrdude -c usbasp -p m1284p -U lfuse:r:-:h -U hfuse:r:-:h -U efuse:r:-:h -U lock:r:-:h
```

**3. Save what's on the chip now** (for the record):

```bash
avrdude -c usbasp -p m1284p -U flash:r:backup/bricked-2026-12-05.hex:i
```

**4. Write the full image** (fixed firmware, the jump at 0x1F800, and your original Optiboot). `-e` erases the chip first, which ISP writing requires. It also erases the saved settings unless the EESAVE fuse is set:

```bash
avrdude -c usbasp -p m1284p -e -U flash:w:firmware/ender3pro-v115-marlin2.1.3-LA-isp-full.hex:i
```

To go back to exactly what ran from 2020 instead, write the full 2020 dump (bootloader included):

```bash
avrdude -c usbasp -p m1284p -e -U flash:w:backup/ender3pro_backup_2020.hex:i
```

**5. Disconnect the USBasp**, plug the printer's USB back in, and switch the printer on. If the screen reports an EEPROM error: Configuration → Restore Defaults → Store Settings. Your calibrated values are built in.

**6. Check that USB flashing works again.** This should print the signature without errors:

```bash
avrdude -p m1284p -c arduino -P /dev/cu.usbserial-2140 -b 115200
```

## Avoiding a related problem: USB back-powering

The USB cable can half-power this board while the printer is switched off. Unplug USB when you're not using it. If you power-cycle with USB plugged in, turn the printer on before plugging in USB, and unplug USB before switching it off. Or cover the 5V pin of the cable's printer end with tape: data still works.
