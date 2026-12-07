#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# Copyright (C) 2026 Thalles Campagnani
#
# Two-stage USB boot of the K3 over fastboot, logging the serial console:
#   1. BootROM FDL: "fastboot stage <SPL image>" + "fastboot continue"
#   2. SPL fastboot (after DRAM init): "fastboot stage <u-boot.itb>" + continue
#   3. optionally type commands at the U-Boot prompt, one at a time
#
# fastboot_chain.py <spl-mkimage.bin> <u-boot.itb> <out-dir> [--cmd CMD]...
# Only send commands that do not write storage.

import argparse
import re
import subprocess
import sys
import time

import serial


class Console:
    def __init__(self, port, logpath):
        self.ser = serial.Serial(port, 115200, timeout=0.05)
        self.log = open(logpath, "w", encoding="utf-8", errors="replace")
        self.t0 = time.monotonic()
        self.buf = ""

    def pump(self):
        data = self.ser.read(4096)
        if data:
            text = data.decode("utf-8", errors="replace").replace("\r", "")
            self.buf += text
            self.log.write(text)
            self.log.flush()

    def wait(self, regex, timeout):
        pat = re.compile(regex)
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            self.pump()
            m = pat.search(self.buf)
            if m:
                self.buf = self.buf[m.end():]
                return True
        return False

    def send(self, line):
        self.log.write(f"\n## host> {line}\n")
        self.ser.write((line + "\n").encode())

    def note(self, text):
        self.log.write(f"\n## {text}\n")
        self.log.flush()


def fastboot(*args, timeout=60):
    r = subprocess.run(["fastboot", *args], capture_output=True, text=True,
                       timeout=timeout)
    return r.returncode, (r.stdout + r.stderr).strip()


def wait_device(product, timeout):
    end = time.monotonic() + timeout
    while time.monotonic() < end:
        r = subprocess.run(["lsusb"], capture_output=True, text=True)
        if product in r.stdout:
            return True
        time.sleep(0.5)
    return False


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("spl")
    ap.add_argument("itb")
    ap.add_argument("out")
    ap.add_argument("--port", default="/dev/ttyUSB1")
    ap.add_argument("--cmd", action="append", default=[])
    ap.add_argument("--cmd-timeout", type=float, default=60.0)
    a = ap.parse_args()

    con = Console(a.port, f"{a.out}/serial.log")
    steps = []

    def step(name, ok, detail=""):
        steps.append((name, ok, detail))
        con.note(f"step {name}: {'ok' if ok else 'FAIL'} {detail}")
        print(f"{name}: {'ok' if ok else 'FAIL'} {detail}")
        return ok

    if not step("bootrom-device", wait_device("361c:", 5)):
        return 1
    rc, out = fastboot("stage", a.spl)
    if not step("bootrom-stage", rc == 0, out.splitlines()[0] if out else ""):
        return 1
    rc, out = fastboot("continue")
    step("bootrom-continue", rc == 0)
    if not step("spl-waiting", con.wait(r"waiting for the next stage", 90)):
        return 1
    if not step("spl-device", wait_device("18d1:4ee0", 15)):
        return 1
    rc, out = fastboot("stage", a.itb, timeout=120)
    if not step("spl-stage", rc == 0, out.splitlines()[0] if out else ""):
        return 1
    rc, out = fastboot("continue")
    step("spl-continue", rc == 0)
    if not step("uboot-prompt", con.wait(r"=> ", 120)):
        return 1
    for c in a.cmd:
        con.send(c)
        step(f"cmd[{c}]", con.wait(r"=> ", a.cmd_timeout))
    con.wait(r"$^", 1)
    return 0 if all(s[1] for s in steps) else 1


if __name__ == "__main__":
    sys.exit(main())
