#
# boot-pad.py
# Creality V1.1.5 (ATmega1284P): the boot section starts at 0x1F800 (BOOTSZ = 1024 words),
# but Optiboot sits only in its top 1 KB at 0x1FC00. After any reset the chip starts at 0x1F800
# and must run into Optiboot. If firmware ever lands there, resets jump into firmware code and
# the bootloader becomes unreachable over USB (this happened on 2026-12-05; recovery needed ISP).
#
# The size limit (board_upload.maximum_size = 129024) keeps firmware below 0x1F800. This script
# also makes every firmware.hex rewrite 0x1F800-0x1FBFF on flash: a JMP to 0x1FC00, then 0xFF,
# so stale bytes from an older, larger build can't hijack the reset either.
#
import pioutil
if pioutil.is_pio_build():
    Import("env")

    PAD_START, PAD_END = 0x1F800, 0x1FC00
    JMP_OPTIBOOT = bytes([0x0C, 0x94, 0x00, 0xFE])   # jmp 0x1FC00 (word address 0xFE00)

    def record(rtype, addr, data):
        body = bytes([len(data), (addr >> 8) & 0xFF, addr & 0xFF, rtype]) + data
        return ":" + body.hex().upper() + "%02X" % ((-sum(body)) & 0xFF) + "\n"

    def pad_hex(source, target, env):
        path = target[0].get_abspath()
        lines = [l for l in open(path) if l.strip()]
        eof = [l for l in lines if l.startswith(":00000001")]
        body = [l for l in lines if not l.startswith(":00000001")]
        data = JMP_OPTIBOOT + b"\xFF" * (PAD_END - PAD_START - len(JMP_OPTIBOOT))
        out = [record(0x02, 0, bytes([0x10, 0x00]))]           # segment 0x1000 -> base 0x10000
        for off in range(0, len(data), 16):
            out.append(record(0x00, (PAD_START + off) & 0xFFFF, data[off:off + 16]))
        with open(path, "w") as f:
            f.writelines(body + out + (eof or [":00000001FF\n"]))
        print("boot-pad: 0x1F800-0x1FBFF = jmp 0x1FC00 + 0xFF in", path)

    env.AddPostAction("$BUILD_DIR/${PROGNAME}.hex", pad_hex)
