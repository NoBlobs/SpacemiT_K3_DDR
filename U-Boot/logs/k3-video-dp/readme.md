<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
<!-- Copyright (C) 2026 Thalles Campagnani -->
# DisplayPort video output (U-Boot proper)

- **Date:** 2026-12-07
- **Goal:** U-Boot console on a display: DPU1 → DP1 (Innosilicon DP
  controller + PHY), which the Muse Pico ITX brings out on its USB-C port
  as DisplayPort alternate mode (ANX7447 + EC negotiate it; U-Boot does
  nothing for the alternate mode).
- **Setup:** USB-C to HDMI adapter on a TV (the TV overscans 1080p, so
  the sides are cut; 1360x768 fits).
- **U-Boot:** `patches-usb` + the work in progress that became
  `patches-video` (9 patches) + `patches-experimental` (DRAM through free
  quickboot); `spacemit_k3_defconfig` + `../../configs/k3_freeqb_fastboot.config`,
  plus `video-test.config` until the series enabled video in the
  defconfig (r69). Boot over USB with `tools/fastboot_chain.py`.
- **Sources:** SpacemiT vendor U-Boot (`drivers/video/spacemit`, GPL-2.0,
  register sequences), Linux power domain series v5 (Yixun Lan, domain
  numbers and power sequences).

## Runs

| Run | What | Result |
|---|---|---|
| r62 | first try | `Video device ... cannot allocate frame buffer memory`: the DPU node needs `bootph-some-ram` |
| r63 | + `bootph-some-ram` | power domain on; `clk_set_rate(mclk)` -110 (gated clock, the frequency change handshake times out); `clk pll1_d4_614p4 already disabled`; board stops |
| r64 | enable clocks before setting rates | mclk and aclk OK; escclk -ENOSYS (mux only, no divider); board stops |
| r65 | -ENOSYS taken as a fixed rate | **picture on the TV** (U-Boot logo); sink DPCD 1.2, 5.4 Gbps × 2; 1920x1080 at 2.7 Gbps × 2 lanes, TU 52.8; board stops right after |
| r66 | PLL1 outputs marked `CLK_IS_CRITICAL` (reparenting mclk had gated `pll1_d4_614p4`, a CPU/bus parent); mode forced to 1360x768 (test only) | 1360x768 at 2.7 Gbps × 1 lane, TU 60.8, whole picture on the TV; still no text, serial silent |
| r67 | markers | UART alive: DPU probe and `video_post_probe` complete, fb at `0x4ff800000` |
| r68 | more markers | stops inside `console_init_r()`: `CONSOLE_MUX` without `SYS_CONSOLE_IS_IN_ENV` (only in the test fragment) |
| r69 | + `SYS_CONSOLE_IS_IN_ENV` | prompt; `setenv stdout serial,vidconsole` probes the video; `version`, `coninfo`, `dm uclass video` shown on the TV |
| r70 | the exact `patches-video` series (video in the defconfig, `stdout`/`stderr` = `serial,vidconsole` in the default environment), EDID mode | `Out: serial,vidconsole` from boot; `bdinfo`: `Video = display-controller@c0440000 active`, 1920x1080x32 |

## Notes

- `CONSOLE_MUX` without `SYS_CONSOLE_IS_IN_ENV` hangs in
  `console_init_r()` (r68); with `VIDEO` both default to y, so the
  defconfig is not affected. Not investigated further.
- The SpacemiT driver never applied the swing/pre-emphasis the sink asks
  for during link training; `patches-video` does (r70 trained at once, so
  that path has not been exercised).
- The SpacemiT driver refuses sinks with a downstream port (DPCD
  `0x005` bit 0, e.g. a DP to HDMI converter); `patches-video` does not,
  and this adapter works.
