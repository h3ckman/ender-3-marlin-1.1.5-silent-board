#!/usr/bin/env python3
"""
Send G-code lines to the printer over USB and print everything it answers.
No extra packages: uses termios directly.

Usage:
  python3 tools/gcode_send.py [--port /dev/cu.usbserial-XXXX] "M502" "M500" "M503"
  python3 tools/gcode_send.py --after-flash      # M502, M500, bed PID autotune, M500, M503

Opening the port restarts the board (DTR), so it waits for Marlin to boot first.
Each line waits for Marlin's "ok"; M303 (PID autotune) may take 10+ minutes.
"""
import argparse, glob, os, select, sys, termios, time

AFTER_FLASH = ["M115", "M502", "M500", "M303 E-1 S65 C8 U1", "M500", "M503"]

def open_port(path, baud=115200):
    fd = os.open(path, os.O_RDWR | os.O_NOCTTY)
    a = termios.tcgetattr(fd)
    speed = getattr(termios, f"B{baud}")
    a[0] = 0                                   # iflag: raw
    a[1] = 0                                   # oflag: raw
    a[2] = termios.CS8 | termios.CREAD | termios.CLOCAL | termios.HUPCL
    a[3] = 0                                   # lflag: raw
    a[4] = a[5] = speed
    a[6][termios.VMIN] = 0
    a[6][termios.VTIME] = 0
    termios.tcsetattr(fd, termios.TCSANOW, a)
    termios.tcflush(fd, termios.TCIOFLUSH)
    return fd

def read_lines(fd, buf, timeout):
    """Yield complete lines until timeout seconds pass with no data."""
    end = time.time() + timeout
    while time.time() < end:
        r, _, _ = select.select([fd], [], [], 0.2)
        if r:
            chunk = os.read(fd, 4096)
            if chunk:
                buf.extend(chunk)
                end = time.time() + timeout
        while b"\n" in buf:
            i = buf.index(b"\n")
            line = bytes(buf[:i]).decode("ascii", "replace").rstrip("\r")
            del buf[:i + 1]
            yield line

def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--port")
    p.add_argument("--after-flash", action="store_true", help="restore settings and tune the bed after a flash")
    p.add_argument("lines", nargs="*")
    a = p.parse_args()
    lines = AFTER_FLASH if a.after_flash else a.lines
    if not lines:
        p.error("no G-code given")
    port = a.port or (sorted(glob.glob("/dev/cu.usbserial*")) or [None])[0]
    if not port:
        sys.exit("No /dev/cu.usbserial* port: is the printer's USB cable plugged in?")
    print(f"# port {port}", flush=True)
    fd = open_port(port)
    buf = bytearray()
    for line in read_lines(fd, buf, 4.0):      # boot messages; quiet for 4 s = booted
        print(line, flush=True)
    for g in lines:
        print(f">>> {g}", flush=True)
        os.write(fd, (g + "\n").encode())
        limit = 1800 if g.startswith("M303") else 30
        start = time.time()
        got_ok = False
        while time.time() - start < limit and not got_ok:
            for line in read_lines(fd, buf, 1.0):
                print(line, flush=True)
                if line.startswith("ok"):
                    got_ok = True
                    break
        if not got_ok:
            print(f"# no ok for {g} after {limit} s; stopping", flush=True)
            sys.exit(1)
    os.close(fd)
    print("# done", flush=True)

if __name__ == "__main__":
    main()
