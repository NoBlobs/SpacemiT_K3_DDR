#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
# USB boot chain, U-Boot bootflow on the UFS, pick a GRUB menu entry
# grub_boot.py <tools-dir> <spl> <itb> <out> <entry-index> [capture-seconds]
import os
import sys
import time

sys.path.insert(0, sys.argv[1])
import fastboot_chain as fc  # noqa: E402

spl, itb, out, entry = sys.argv[2], sys.argv[3], sys.argv[4], int(sys.argv[5])
cap = int(sys.argv[6]) if len(sys.argv) > 6 else 180
os.makedirs(out, exist_ok=True)
con = fc.Console("/dev/ttyUSB1", f"{out}/serial.log")


def step(name, ok, detail=""):
    con.note(f"step {name}: {'ok' if ok else 'FAIL'} {detail}")
    print(f"{name}: {'ok' if ok else 'FAIL'} {detail}", flush=True)
    if not ok:
        sys.exit(1)


step("bootrom-device", fc.wait_device("361c:", 5))
rc, o = fc.fastboot("stage", spl)
step("bootrom-stage", rc == 0)
fc.fastboot("continue")
step("spl-waiting", con.wait(r"waiting for the next stage", 90))
step("spl-device", fc.wait_device("18d1:4ee0", 15))
rc, o = fc.fastboot("stage", itb, timeout=120)
step("spl-stage", rc == 0)
fc.fastboot("continue")
step("uboot-prompt", con.wait(r"=> ", 120))
for c in ("scsi scan", "bootflow scan -l scsi", "bootflow select 0"):
    con.send(c)
    step(f"cmd[{c}]", con.wait(r"=> ", 120))
con.send("bootflow boot")
step("grub-menu", con.wait(r"executed automatically", 60))
for _ in range(entry):
    con.ser.write(b"\x1b[B")
    time.sleep(0.3)
time.sleep(0.5)
con.note(f"host: {entry} x down, enter")
con.ser.write(b"\r")
end = time.monotonic() + cap
while time.monotonic() < end:
    con.pump()
print("captured")
