#!/usr/bin/env python3
"""Build a full-chip image for ISP programming (USBasp etc.) of the Creality V1.1.5 board.

Usage: python3 tools/make_isp_image.py APP.hex BOOTLOADER_SOURCE.hex OUT.hex

- APP.hex: a firmware build (must end below 0x1F800; boot-pad.py already puts
  "jmp 0x1FC00" + 0xFF in 0x1F800-0x1FBFF).
- BOOTLOADER_SOURCE.hex: a full dump that contains this board's Optiboot at
  0x1FC00-0x1FFFF (backup/ender3pro_backup_2020.hex).
- OUT.hex: app + gap + Optiboot, for "avrdude -c usbasp -e -U flash:w:OUT.hex:i".
"""
import sys

BOOT_SECTION, OPTIBOOT, FLASH_END = 0x1F800, 0x1FC00, 0x20000
JMP_OPTIBOOT = bytes([0x0C, 0x94, 0x00, 0xFE])   # jmp 0x1FC00


def load(path):
    mem, base = {}, 0
    for n, line in enumerate(open(path), 1):
        line = line.strip()
        if not line:
            continue
        b = bytes.fromhex(line[1:])
        if sum(b) & 0xFF:
            sys.exit(f"{path}:{n}: bad checksum")
        cnt, addr, rtype = b[0], (b[1] << 8) | b[2], b[3]
        if rtype == 0:
            for i in range(cnt):
                mem[base + addr + i] = b[4 + i]
        elif rtype == 2:
            base = ((b[4] << 8) | b[5]) << 4
        elif rtype == 4:
            base = ((b[4] << 8) | b[5]) << 16
    return mem


def record(rtype, addr, data):
    body = bytes([len(data), (addr >> 8) & 0xFF, addr & 0xFF, rtype]) + data
    return ":" + body.hex().upper() + "%02X" % ((-sum(body)) & 0xFF) + "\n"


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    app, boot = load(sys.argv[1]), load(sys.argv[2])
    app_top = max(a for a in app if a < BOOT_SECTION)
    if any(BOOT_SECTION <= a < OPTIBOOT and app[a] != 0xFF for a in app if a >= BOOT_SECTION + 4):
        sys.exit("app has data in the boot section gap")
    loader = bytes(boot.get(a, 0xFF) for a in range(OPTIBOOT, FLASH_END))
    if loader[:4] == b"\xff" * 4:
        sys.exit("no bootloader at 0x1FC00 in " + sys.argv[2])
    image = bytearray(b"\xff" * FLASH_END)
    for a, v in app.items():
        if a < BOOT_SECTION:
            image[a] = v
    image[BOOT_SECTION:BOOT_SECTION + 4] = JMP_OPTIBOOT
    image[OPTIBOOT:FLASH_END] = loader
    out, seg = [], None
    for off in range(0, FLASH_END, 16):
        chunk = bytes(image[off:off + 16])
        if chunk == b"\xff" * 16 and not (BOOT_SECTION <= off < BOOT_SECTION + 16):
            continue
        if off >> 16 != seg:
            seg = off >> 16
            out.append(record(0x02, 0, bytes([(seg << 12) >> 8 & 0xFF, 0])))
        out.append(record(0x00, off & 0xFFFF, chunk))
    out.append(":00000001FF\n")
    open(sys.argv[3], "w").writelines(out)
    print(f"{sys.argv[3]}: app to {app_top:#x}, jmp 0x1FC00 at 0x1F800, Optiboot {len(loader.rstrip(b'\xff'))} bytes at 0x1FC00")


if __name__ == "__main__":
    main()
