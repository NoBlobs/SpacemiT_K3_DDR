#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Thalles Campagnani
#
# r75/r76 of experiment 034: write the E1 envelope to the SPI NOR at
# bootinfo + 0x10000 by hand from U-Boot proper, then quickboot from it.
#
# write_e1.py <tools-dir> <spl-mkimage.bin> <u-boot.itb> <E1.bin> <out-dir>
#
# 1. USB chain (BootROM FDL -> SPL, quickboot from the SPI -> U-Boot proper).
# 2. The 40 KiB region 0x10000..0x1a000 (10 erase sectors) is read; the
#    image written is E1 (0x9800 B) + the region's original last 0x800
#    bytes, so only the envelope changes. "fastboot flash" through a raw
#    partition, then read back: CRC of the region and envelope CRC.
# 3. Power cycle into FDL (U-Boot "reset" does not bring the BootROM back
#    to FDL: r75), then R76_ONLY=1: the chain is run again and the SPL has
#    to report the E1 CRC and a clean memory test.
import os
import re
import struct
import sys
import time
import zlib

sys.path.insert(0, sys.argv[1])
import fastboot_chain as fc  # noqa: E402

spl, itb, e1file, out = sys.argv[2:6]
os.makedirs(out, exist_ok=True)
REG, SIZE, ENV = 0x10000, 0xa000, 0x9800
BUF = 0x120000000
R76_ONLY = os.environ.get("R76_ONLY") == "1"
LOG = f"{out}/serial{'-r76' if R76_ONLY else ''}.log"
con = fc.Console("/dev/ttyUSB1", LOG)


def step(name, cond, detail=""):
    con.note(f"step {name}: {'ok' if cond else 'FAIL'} {detail}")
    print(f"{name}: {'ok' if cond else 'FAIL'} {detail}", flush=True)
    if not cond:
        sys.exit(1)


def cmd(line, timeout=60):
    con.buf = ""
    con.send(line)
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        con.pump()
        m = re.search(r"(^|\n)=> ", con.buf)
        if m:
            o = con.buf[:m.start()]
            con.buf = con.buf[m.end():]
            return o
    step(f"cmd[{line}]", False, "timeout")


def crc_of(addr, size):
    o = cmd(f"crc32 {addr:#x} {size:#x}")
    m = re.search(r"==> ([0-9a-f]{8})", o)
    step(f"crc32 {addr:#x}+{size:#x}", m, m.group(1) if m else o)
    return int(m.group(1), 16)


def chain(tag):
    step(f"{tag} bootrom-device", fc.wait_device("361c:", 30))
    rc, o = fc.fastboot("stage", spl)
    step(f"{tag} bootrom-stage", rc == 0)
    fc.fastboot("continue")
    m = con.wait(r"waiting for the next stage", 90)
    step(f"{tag} spl-waiting", m)
    step(f"{tag} spl-device", fc.wait_device("18d1:4ee0", 15))
    rc, o = fc.fastboot("stage", itb, timeout=120)
    step(f"{tag} spl-stage", rc == 0)
    fc.fastboot("continue")
    step(f"{tag} uboot-prompt", con.wait(r"(^|\n)=> ", 120))
    time.sleep(1)
    con.pump()
    con.buf = ""


e1 = open(e1file, "rb").read()
step("e1-file", len(e1) == ENV and e1[:4] == b"DDRT"
     and zlib.crc32(e1[8:]) == struct.unpack_from("<I", e1, 4)[0])
e1crc = struct.unpack_from("<I", e1, 4)[0]

if R76_ONLY:
    con.note("r76: chain, quickboot from E1 in the SPI")
    chain("r76")
    r76 = open(LOG, encoding="utf-8", errors="replace").read()
    step("r76 spl-crc", f"CRC {e1crc:08x} ok" in r76, f"{e1crc:08x}")
    step("r76 memtest", "FREE QB: memtest clean" in r76)
    print("ALL OK", flush=True)
    sys.exit(0)

con.note("r75: chain, write E1")
chain("r75")
o = cmd("sf probe")
step("sf-probe", "w25q64dw" in o, o.strip().splitlines()[-1] if o.strip() else "")
cmd(f"sf read {BUF:#x} {REG:#x} {SIZE:#x}")
orig_region = crc_of(BUF, SIZE)
orig_env = crc_of(BUF + 8, ENV - 8)
o = cmd(f"md.b {BUF + ENV:#x} {SIZE - ENV:#x}")
tail = bytearray()
for line in o.splitlines():
    m = re.match(r"^([0-9a-f]{9}):((?: [0-9a-f]{2}){1,16})", line)
    if m:
        tail += bytes(int(x, 16) for x in m.group(2).split())
step("tail-dump", len(tail) == SIZE - ENV, f"{len(tail):#x} bytes, "
     f"{'all ff' if tail == b'\xff' * len(tail) else 'not erased'}")
open(f"{out}/region-tail-0x19800.bin", "wb").write(tail)
image = e1 + bytes(tail)
ifile = f"{out}/e1-region.bin"
open(ifile, "wb").write(image)
icrc = zlib.crc32(image)
con.note(f"region crc before {orig_region:08x}, envelope crc before {orig_env:08x}, "
         f"image crc {icrc:08x}, E1 crc {e1crc:08x}")

cmd(f'setenv fastboot_raw_partition_ddrt "{REG:#x} {SIZE:#x}"')
con.buf = ""
con.send("fastboot usb 0")
step("proper-device", fc.wait_device("18d1:4ee0", 20))
time.sleep(1)
rc, o = fc.fastboot("getvar", "partition-size:ddrt")
con.note(f"host> fastboot getvar partition-size:ddrt: {o}")
rc, o = fc.fastboot("flash", "ddrt", ifile, timeout=120)
con.note(f"host> fastboot flash ddrt: rc {rc}\n{o}")
step("fastboot-flash", rc == 0, o.splitlines()[-1] if o else "")
con.pump()
con.ser.write(b"\x03")
step("ctrlc-prompt", con.wait(r"(^|\n)=> ", 20))
time.sleep(0.5)
con.pump()
con.buf = ""
cmd(f"sf read {BUF:#x} {REG:#x} {SIZE:#x}")
step("region-verify", crc_of(BUF, SIZE) == icrc, f"image {icrc:08x}")
step("envelope-verify", crc_of(BUF + 8, ENV - 8) == e1crc, f"E1 {e1crc:08x}")

con.note("r75 done: power cycle into FDL, then R76_ONLY=1")
print("written; power cycle the board into FDL for r76", flush=True)
