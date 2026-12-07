#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# usage: [RESUME=1] spi_flash_test.py tools <spl-mkimage.bin> <u-boot.itb> <out-dir>
# r61: USB boot chain, then "fastboot flash" of the last 64 KiB SPI NOR sector
# from U-Boot proper, verified with crc32 and restored to its original content.
import os
import re
import subprocess
import sys
import time
import zlib

sys.path.insert(0, sys.argv[1])  # tools/
import fastboot_chain as fc  # noqa: E402

spl, itb, out = sys.argv[2], sys.argv[3], sys.argv[4]
os.makedirs(out, exist_ok=True)
RESUME = os.environ.get("RESUME") == "1"
con = fc.Console("/dev/ttyUSB1", f"{out}/serial{'-resume' if RESUME else ''}.log")
ok = True


def step(name, cond, detail="", fatal=True):
    global ok
    ok &= bool(cond)
    con.note(f"step {name}: {'ok' if cond else 'FAIL'} {detail}")
    print(f"{name}: {'ok' if cond else 'FAIL'} {detail}", flush=True)
    if not cond and fatal:
        sys.exit(1)


def cmd(line, timeout=60):
    """Send a console command, return its output up to the next prompt."""
    con.buf = ""
    con.send(line)
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        con.pump()
        m = re.search(r"(^|\n)=> ", con.buf)
        if m:
            outp = con.buf[:m.start()]
            con.buf = con.buf[m.end():]
            return outp
    step(f"cmd[{line}]", False, "timeout")


def crc_of(addr, size):
    o = cmd(f"crc32 {addr:#x} {size:#x}")
    m = re.search(r"==> ([0-9a-f]{8})", o)
    step(f"crc32 {addr:#x}", m, m.group(1) if m else o)
    return int(m.group(1), 16)


if not RESUME:
    step("bootrom-device", fc.wait_device("361c:", 5))
    rc, o = fc.fastboot("stage", spl)
    step("bootrom-stage", rc == 0, o.splitlines()[0] if o else "")
    fc.fastboot("continue")
    step("spl-waiting", con.wait(r"waiting for the next stage", 90))
    step("spl-device", fc.wait_device("18d1:4ee0", 15))
    rc, o = fc.fastboot("stage", itb, timeout=120)
    step("spl-stage", rc == 0, o.splitlines()[0] if o else "")
    fc.fastboot("continue")
    step("uboot-prompt", con.wait(r"=> ", 120))
time.sleep(1)
con.pump()
con.buf = ""

cmd("version")
o = cmd("sf probe")
m = re.search(r"total (\d+) MiB", o)
step("sf-probe", m, o.strip().splitlines()[-1] if o.strip() else "")
size = int(m.group(1)) << 20
sec = 0x10000
off = size - sec
BAK, CHK, RES = 0x120000000, 0x121000000, 0x122000000

cmd(f"sf read {BAK:#x} {off:#x} {sec:#x}")
orig = crc_of(BAK, sec)
cmd(f"md.b {BAK:#x} 0x40")

pattern = os.urandom(sec)
if zlib.crc32(pattern) == orig:
    pattern = os.urandom(sec)
pfile = f"{out}/pattern.bin"
open(pfile, "wb").write(pattern)
pcrc = zlib.crc32(pattern)
con.note(f"region {off:#x}+{sec:#x}, original crc {orig:08x}, pattern crc {pcrc:08x}")

cmd(f'setenv fastboot_raw_partition_test "{off:#x} {sec:#x}"')
con.buf = ""
con.send("fastboot usb 0")
step("proper-device", fc.wait_device("18d1:4ee0", 20))
time.sleep(1)
rc, o = fc.fastboot("getvar", "product")
con.note(f"host> fastboot getvar product: {o}")
rc, o = fc.fastboot("getvar", "partition-size:test")
con.note(f"host> fastboot getvar partition-size:test: {o}")
rc, o = fc.fastboot("flash", "test", pfile, timeout=120)
con.note(f"host> fastboot flash test: rc {rc}\n{o}")
step("fastboot-flash", rc == 0, o.splitlines()[-1] if o else "", fatal=False)
con.pump()
con.ser.write(b"\x03")
step("ctrlc-prompt", con.wait(r"=> ", 20))
time.sleep(0.5)
con.pump()
con.buf = ""

cmd(f"sf read {CHK:#x} {off:#x} {sec:#x}")
got = crc_of(CHK, sec)
step("flash-verify", got == pcrc, f"{got:08x} vs pattern {pcrc:08x}", fatal=False)

cmd(f"sf update {BAK:#x} {off:#x} {sec:#x}", timeout=120)
cmd(f"sf read {RES:#x} {off:#x} {sec:#x}")
back = crc_of(RES, sec)
step("restore-verify", back == orig, f"{back:08x} vs original {orig:08x}")
con.wait(r"$^", 1)
print("ALL OK" if ok else "FAILED")
