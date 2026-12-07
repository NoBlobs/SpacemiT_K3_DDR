<!-- SPDX-License-Identifier: GPL-2.0-or-later -->
# Questions for the specification team (docsClean)

Open questions from the clean team, raised by experiments on the K3 board.
Each question asks for **interface facts** (register indices, values, order,
timing, conditions, data formats) — never for vendor code. Answers should go
into `docsClean/` as usual; the clean team will then verify them on the
board and cite them.

Notation: PHY CSR indices are host DPHY word indices (ARC address
`0x90000000 + 2*index`). "DevInit" is `SequenceCtrl[0]`.

## Status after docsClean `b03a788` (2026-11-15)

| Question | Status |
|---|---|
| Q1 DevInit write list | **Partly answered**: 6 phases, 507 writes; phases 1–4 fully specified; phase 5 lacks the values of its timing registers; phase 6 lacks the per-lane values (see F1, F2) |
| Q2 PHY PLL | **Answered**: the PMU does not program or poll the PLL; `QBPll*` are read back from `0x20088–0x2008c`, `0x2004a–0x2004c` |
| Q3 Period calibration | **Answered**, with one inconsistency (F3) |
| Q4 DRAM reset / ACSM | **Partly answered**: MemResetL/tINIT order and waits given; ACSM encoding and MRW/MRR issuance declared an open gap (docsClean/15 §8) (F4, F5) |
| Q5 Other registers | **Answered** (`0xc0080`, `0xc0086` only; no P-state SRAM; DMEM `0x80000400+` runtime words) |
| Q6 Completion criteria | **Answered** (markers in docsClean/14) |
| Q7 Corrections | **Answered** (BR-09 rewritten; `0x20011` = `0x006f` → `0x000f`; group `0x11` = power-on reset values) |

## Status after docsClean `0041e77` (2026-11-15)

| Follow-up | Status |
|---|---|
| F1 Phase 5 values | **Answered**: phases restructured; DRAM reset / PLL sequencing is now step 3.5 with every write and wait, for both `PllBypassEn` branches |
| F2 Phase 6 per-lane | **Partly answered**: phase 6 = ACSM flush, MemResetL release, MRW/MPC burst, post-DevInit lane state; per-lane values still vague (G6); 507-write accounting not given |
| F3 Bucket codes | **Answered**: deterministic from `DRAMFreq`/`DfiFreqRatio` (`f_lo`, `f_hi`); 6400 MT/s → `0x20012 = 0x7353`, `0x20186 = 0x0073`; `0x20187 = 0x100d5` (`0x0041`) |
| F4 Commands in DevInit | **Answered**: MRW (MR19, MR18, MR1, …) and ZQ/MPC through the ACSM in phase 6 |
| F5 ACSM encoding | **Mostly answered**: control `0x20020–0x20027`, 4-halfword entries, MRW-1/MRW-2 and NOP formats; MRR readback and training patterns still open (docsClean/15 §8) |
| F6 Streaming framing | **Answered**: no separate count word; matches our `mbox_stream` |
| F7 Constant counters | **Answered**: counters latch on the **falling edge of `0x200e3` bit 10** (`0x800 → 0xc00 → delay(10) → 0x800`); `0x240` is the unlatched seed; reference `T_ca` = `0x82–0x86`, `T_dq` stays `0x40` |

## Follow-up questions after `0041e77`

### G1 — Step 3.6 per-rank DQ calibration loop
Runs on the reference board (`DRAMFreq = 6400 ≥ 1600`) but only its entry
and exit writes are given. Please give the loop body: registers, values,
waits, termination condition and results written, per rank.

### G2 — `delay(n)` units for `scaled ≥ 16`
For `scaled < 16` the helper does one dummy read of `0x20024`. For
`scaled ≥ 16` it polls the RTC — how many RTC ticks (AUX `0x104`, 400 MHz on
this board) per scaled unit? Are "scaled timer units" (e.g. `130,000,000` in
step 3.4, `200,000,000` for tINIT3) and "short-delay units" (`10,000` in step
3.5.12) the same helper? At 1 tick/unit step 3.4 alone would wait 162–325 ms.

### G3 — Writes from `b03a788` no longer listed
`b03a788` listed a channel-release loop (`0x2f0a0` pulses, `0x20027 =
0x8000`, 23-tick waits), `0x000a4 = 0`, `0x2007a`/`0x2007e` masks,
`0xc0080 = 3`, `0x20049 = 1`, `0x20061 = 2`, and a DQ block reset on
`0x1f00f`/`0x1f0d9`/`0x1f0ac` with `0x2007a = 2` for channel B. `0041e77`
drops them from phases 1–3 (some reappear in 6.3). Are they removed, or do
they still run — where?

### G4 — `0xc0080` and the clock shift
Phase 2 reads `0xc0080` to compute the shift at `0x80000404`. The host table
writes `0xc0080 = 3` (shift `1`). Does the PMU ever write `0xc0080` (`b03a788`
said `2 → 3 → 7` in phase 6)? If it becomes `7`, is `0x80000404` recomputed?

### G5 — Phase 6.2 mode-register burst
1. Source of each MR value (message-block fields? `MR19 = 0x10`,
   `MR18 = 0x0d`, `MR1 = 0xb0`, …) and the full ordered list of 18 MRs.
2. Chip-select rule (`cs = 3` broadcast, but `MR17` per rank, `cs = 1`).
3. NOP cycles between commands (`0x2b00` = 2 units: how computed?).
4. ZQ/MPC command encoding in the ACSM entry.
5. `0x20041 + pstate` meaning; "if the post-reset state bit is active" —
   which register and bit?
6. When is the ACSM run per command (once per MRW pair, or the whole burst)?

### G6 — Phase 6.3 values
Values of `0x20044`, the per-rank/lane timing registers, `0x01f00a`; what is
`byte[0x80000b68]` (offset `0xb68` is past the documented message block)?

### G7 — `0x100d5` value
We read `0x100d5 = 0x19a–0x1bf` before calibration (experiment 006); the
reference copies `0x0041` to `0x20187`. Which DevInit step changes `0x100d5`
to `0x41`?

### G8 — `byte[0x80000008]` tests
Step 3.1 tests `byte[0x80000008] & 0x20` "(or `Pstate & 0x20`)" and step 3.2
uses `byte[0x80000008] & 0x80` / `& 1` for `0x2008b`. Offset `0x08` is
`DfiFreqRatio` (`4`) and `Pstate` is offset `0x04`. Which byte is tested?

### G9 — `0x01<r>0a3` save point
Step 3.3 says the four `0x01<r>0a3` are saved "earlier in DevInit". In which
phase, and are they restored before or after the phase 6 MRW burst?

## Follow-up questions

### F1 — Phase 5 register values
docsClean/07 phase 5 says "configure the PHY reset/timing control registers"
`0x20078 = 0x8000`, `0x20070`, `0x20071`, `0x20053`, `0x200e0`–`0x200e2`,
`0x200c3`, `0x20020`, `0x2002a`, but gives values only for `0x20078`. Please
give the value (or formula and message-block inputs) and order of every write
of phase 5, including any read-modify-write masks.

### F2 — Phase 6 per-lane initialization
Values and order of the writes to `0x01<r><l>50`, `0x01<r><l>51` (all 36
lanes) and `0x1f00a`, and of the `0xc0080` sequence `2 → 3 → … → 7` (what
happens between `3` and `7`). Also: of the 507 DevInit writes, which are not
listed in phases 1–6 (the phases list far fewer than 507)?

### F3 — Bucket codes are inconsistent
The new coarse/fine table (`coarse` `0x20…0x70` in bits [7:4], `fine` in
[3:0] and [11:8]) with the formula `(bucket3 << 12) | (fine << 8) | coarse |
fine` does not produce the documented results `0x3221`/`0x4332` (and
`0x20186 = (bucket3 << 4) | fine` does not give `0x0201`/`0x0302`). With
`DRAMFreq = 6400`, `DfiFreqRatio = 4`, `val = 1600` falls in `800..1799`
(`coarse 0x50`, `fine 3`) — yet the reference result alternates between
`0x3221` and `0x4332` with the measured `2*T_ca` (798..800). Please give:
1. which value is classified (`DRAMFreq/DfiFreqRatio` or `2*T_ca`);
2. how `bucket3` is derived from the measured counter;
3. the exact bit layout of `0x20012` and `0x20186` with a worked example.

### F4 — Commands during DevInit
Does DevInit issue any DRAM command (MRW, MRR, MPC, ZQ, WCK2CK sync) at all,
or does it end after phase 6 with the DRAM only reset? If commands are issued,
in which phase, and through which mechanism?

### F5 — ACSM encoding (docsClean/15 §8)
Still the main blocker for MRW/MRR. Any interface facts about the ACSM
sequencer: entry format, start/stop/poll registers in `0x40000–0x40fff`,
where the 1,845 post-training non-zero halfwords come from (written by the
PMU during which stage), and the meaning of the first entries (offset 8 =
`0xc9d8`).

### F6 — Streaming framing
BR-09 now says a stream is `0x08`, then a **count word** `len`, then the
header `(id << 16) | len`, then `len` payload words. Our firmware sends
`0x08`, then the header (whose low half is `len`), then `len` words, and the
vendor host receiver (`j = count`, then `j + 1` items) consumes it correctly
(experiments 001–005). Please confirm whether the reference sends a separate
count word before the header, and if so how the host loop stays in step.

### F7 — Period counters read a constant after the documented enable
Experiment 006 (DevInit phases 1–4 exactly as b03a788): after
`0x200e3 |= 0x0c00` and `0x200e5 &= 0xffe0`, `0x300bf` and `0x100e0` read
**`0x240`** on both PHYs (`& 0x1ff` = `0x40`), constant from 145 ns to 2 ms
after the enable; `0x200e3` and `0x200e5` read `0x0000` before the enable.
`0x100d5` meanwhile reads `0x19a`/`0x19f`/`0x1bf` (varies per controller and
boot, ≈ the expected ~400). Delay divisor `0x8000045a` = 4.
1. In the reference run, what do `0x200e3` and `0x200e5` read before and
   after the enable (exact values)?
2. Is any other register written between phase 2 and the enable that we are
   missing (phase 3 lists `0x000a4`, `0x20073`, `0x20072`, `0x2007a`,
   `0x2007e`, `0xc0080`, the DQ block reset)? Exact order of the phase 3
   writes, please.
3. "10 hardware RTC ticks": raw AUX `0x104` counts (25 ns at 400 MHz) or the
   scaled delay unit using the divisor at `0x8000045a`? What does one scaled
   tick equal?
4. Is the reference `T_ca` (0x190) really read from `0x300bf & 0x1ff`, or from
   another register (e.g. `0x100d5`, which the spec copies to `0x20187`)?
5. Which bit of `0x300bf`/`0x100e0` means "measurement valid" (we see bit 9)?

## Context: what we already measured

- [exp 000/001] Our PMU firmware runs on both PHYs; the PMU-side mailbox
  works with the **opposite polarity of docsClean BR-09** (wait status
  `0x90180008[0] == 1`, write data, `0x90180066 = 0`, wait status `== 0`,
  `0x90180066 = 1`). Please re-check BR-09.
- [exp 002] The PMU reads all 5170 `phypara` CSRs and the ACSM identically to
  the host. Before training the ACSM SRAM holds random power-on data.
- [exp 003] Following docsClean/07 "DevInit master clock-period calibration"
  literally (save `0x20011`, clear bits [6:5], write `0x200e3 = 1`, read
  `0x300bf` / `0x100e0`), both period counters read **0** for at least 8 ms,
  on both PHYs. `0x20011` reads `0x006f` before DevInit (host table value),
  not `0x0041`. `0x200c9` reads 0.
- [exp 004] Read-only scan of `0x20000–0x203ff`, `0x40000–0x401ff`,
  `0xc0000–0xc00ff` at PMU start: ACSM control range all zero;
  `0x200c3 = 1`, `0x200c6 = 0x10`, `0x200cd = 1`, `0x200cf = 0x1f`.
- [exp 005] `0x200c5`, `0x200c7`, `0x200ca`, `0x200cc` are not implemented
  (writes ignored); writing `0x200c3 = 0` changes nothing observable.
- [public code] The K3 PHY is the Synopsys DWC LPDDR5 PHY of the NXP i.MX95
  (identical host pre-training table). The PHY-internal PLL appears to be
  programmed by the PMU firmware (message-block outputs `QBPllUPllProg0..3`,
  `QBPllCtrl1/4/5`).

Details: `logsRefs/000`–`005` and `docs/hardware/`.

## Q1 — Complete DevInit CSR write list

docsClean/07 says DevInit (`SequenceCtrl = 0x0001`) performs **68 CSR writes**
in ~7 ms, but documents only the clock-period calibration and mentions
`0x40020`, `0x400fd`, `0x40100`, `0xc0086`.

1. Please list **every** CSR write DevInit performs, **in execution order**:
   index, value (or formula and its inputs from the message block), and any
   read-modify-write mask.
2. For each read/poll DevInit performs between writes: index, bit/mask,
   expected value, and timeout or delay (in RTC ticks or µs).
3. Mark which writes depend on `DRAMFreq`, `DfiFreqRatio`, `PllBypassEn`,
   `Pstate`, `CsPresentChA/B`, `X8Mode`, `EnabledDQsChA/B`, MR inputs, and
   which are constants.
4. Which of those writes are not visible in `phypara` (registers outside the
   69 segments)?

## Q2 — PHY PLL bring-up

1. Which CSRs does the PMU firmware use to program and enable the PHY PLL?
   Index, value at 6400 MT/s and at 4800 MT/s, and the order (including power
   down/up, reset, bypass).
2. How is PLL lock detected? Index and bit of the lock status, expected value,
   and the wait/timeout used. Is `0x200c9` the lock status, and what value
   indicates lock?
3. How are `QBPllUPllProg0..3`, `QBPllCtrl1`, `QBPllCtrl4`, `QBPllCtrl5`
   (message block `0x130`–`0x13c`) obtained: computed from `DRAMFreq`, read
   back from CSRs, or both? Which CSR does each value correspond to?
4. What do `0x200c3`, `0x200c6`, `0x200cd`, `0x200cf` do (reset values
   1 / `0x10` / 1 / `0x1f` on the K3)?
5. Does the quickboot firmware write the `QBPll*` values back into the PLL
   CSRs? If so, which CSRs, in which order?

## Q3 — Clock-period calibration preconditions

Our attempt of docsClean/07 leaves `0x300bf` and `0x100e0` at 0.

1. What must be true before the trigger (PLL locked? specific clock enable
   such as `0xc0080`? DFI clock running? a lane/ANIB enable)?
2. What exactly is written to `0x200e3` (value, pulse or level, how long held)?
3. How does the firmware know the measurement is complete (poll a busy bit,
   fixed delay)? How long does it take?
4. Is the `0x20011` "original value `0x0041`" the value **after** a DevInit
   that started from `0x006f`? Which bits change and why?
5. What are the `coarse`/`fine`/`bucket3` codes for every interval of the
   five thresholds (not only intervals 2 and 3)?
6. What does "when the P-state parameter is 0" refer to exactly
   (message-block `Pstate` byte, which reads `0x30` on the reference board, or
   another field)?

## Q4 — DRAM reset and initialization during DevInit

1. Who drives DRAM `RESET_n` during DevInit, and through which CSR(s)
   (`0x20060` MemResetL? others)? Values and timing (tINIT0..tINIT5 in RTC
   ticks or µs as implemented).
2. How are LPDDR5 commands (MRW, MRR, ZQ start/latch, WCK2CK sync, CAS)
   issued during DevInit: through the ACSM SRAM (`0x41000`, ARC
   `0x90082000`), another command buffer, or dedicated CSRs?
3. **ACSM command encoding:** the format of one ACSM SRAM entry (field layout
   per halfword: command, CA bits, chip select, delay/repeat, end marker), how
   a sequence is located (start/end index CSRs), and how it is started and
   completion detected (`0x40020`, `0x400fd`, `0x40100`, others: index, value,
   polarity).
4. The exact DevInit command sequence for the reference topology (2 ranks per
   channel, x16, 6400 MT/s): order of MRW (MR number, value source in the
   message block), waits between commands, ZQ handling, per-channel/per-rank
   ordering, `CATerminatingRank` use.
5. How does the firmware read MRR results (which CSR returns the data, per
   channel/rank/byte)? We want MR5–MR8 as an oracle.
6. What sets `0xc0086 = 3` and `0x20060` to its post-DevInit value, and what
   do `0x09080b` / `0x09080c` represent?

## Q5 — Other registers DevInit depends on

1. Group `0x0c` and `0x0d`: which registers besides the mailbox does the
   firmware read or write during DevInit (e.g. `0xc0080`, `0xc0086`,
   `0xd0036`)?
2. Does DevInit use the P-state SRAM (`0xa0000`) or the "descriptor transfer"
   windows `0x90000000 + 2*index` / `0x9001e000 + 2*index` described in
   docsClean/12? If so, what is the descriptor format (6-byte records?), where
   do they live in DMEM, and what do they contain at DevInit?
3. docsClean/12 says the host parameter area `0x80000400–0x800009a3` is
   required input (ODT near `0x80000424`). Which fields of that area does
   DevInit use, with layout (offset, size, meaning)? (Our firmware currently
   ignores it.)

## Q6 — Completion criteria for DevInit

1. Which observable state proves DevInit succeeded (CSR values, `0x100a3`
   change, status bits), as opposed to the values the host table already
   wrote (`0x100a3 = 0x0b33` is present before the PMU runs)?
2. Which major message codes does DevInit emit, in which order, for the
   reference board (`0x0d`, `0x00`?), and what does each mark?

## Q7 — Corrections to verify

1. BR-09 mailbox polarity (see Context).
2. docsClean/07 `0x20011` restore value `0x0041` vs. measured `0x006f`.
3. docsClean/02 "group `0x11` never written by host tables": 1024 of its
   registers are non-zero before training (exp 002). Reset values or written
   by something else?

### G10 — Period counters saturate after step 3.5
Experiment 007 (0041e77 sequence, `PllBypassEn = 0`, `delay` = 1 RTC tick
per scaled unit): a test latch before step 3.5 returns `0x0240`; after step
3.5 the idle value is `0x0400` and the latch returns **`0x17ff`** on both
counters (saturated), independent of a 0–10 µs window. Reference is
`0x82–0x86`.
1. What do `0x300bf`/`0x100e0` read (raw) just before and after the latch in
   the reference run?
2. Does step 3.5 rely on a PLL lock or status poll that is not listed
   (e.g. `0x200c9`)? Which register shows that the PHY clock runs again?
3. How long do the reference waits of step 3.5 take in RTC ticks (G2)?
4. Run 3 of experiment 007: the change happens when `0x20078 = 2`,
   `0x200a2 = 2` are written; scaling every step 3.5 wait by 10 or 100 does
   not help. What do `0x200a2` and `0x20078` select, and what must be true
   for the counters to measure with `0x200a2 = 2`?
5. Run 4: after step 3.5, `0x20078[0] = 1` holds the counters at `0x240`;
   `0x200a2[1] = 1` saturates them (`0x17ff`); `0x200a2 = 1` gives `0x250`
   (80). Is `0x200a2[1:0]` a clock-source select (1 = reference/bypass,
   2 = PHY PLL)? If so, what starts or locks the source selected by `2`, and
   which register reports it?

### G11 — ACSM busy before start
`0x20021` already reads `1` before the first `0x20020 = 1` and stays `1`
for 25,000 polls. What does it read in the reference before the first run,
and what enables the sequencer (clock, `0xc0080`, a phase 6 write)?

## Status after docsClean `991bb0f` (2026-11-15)

| Follow-up | Status |
|---|---|
| G1 Step 3.6 loop | **Answered** (broadcast setup, 5-step evaluation against `0x01r0d5` ±14 %, result in `0x01r02d`); some details open (H2) |
| G2 Delay units | **Answered**: two helpers, `delay_dfi_clks(n)` (`(n+1)>>shift` RTC ticks) and `delay_ps_or_clks(ps, min_clks)`; e.g. step 3.4 = 130 µs, step 3.5.12 = 400 µs |
| G3 Writes dropped from b03a788 | **Answered**: channel-release loop gone (`0x20027` never `0x8000`, `0x20049` never `1`, `0x20061` never `2`); `0x2f0a0` pulse location still open (H5) |
| G4 `0xc0080` | **Answered**: PMU only reads it (phase 2); the host does `2 → 3 → 7` |
| G5 MRW burst | **Mostly answered**: values from message block `0x5a`–`0xcd`, `cs` rules, one ACSM run per burst bracketed by `0x20041 = 1/0`, fixed `0x2b00` NOP; ZQ/MPC encoding and "post-reset state bit" still open (H4) |
| G6 Phase 6.3 | **Answered**: `0x20042 = 0x0108`, `0x20044 = 2`, `0x01r0a3` restore, `0x50/0x51` unchanged, `0x000a4 = 1`; PMU never writes `0xc0086` |
| G7 `0x100d5` | **Answered**: read-only hardware value, becomes `0x41` after PLL lock and step 3.6 |
| G8 `byte[8]` tests | **Answered**: `Pstate` (`byte[4]`) is tested, not `DfiFreqRatio` |
| G9 `0x01r0a3` save | **Answered**: saved in step 3.3, restored in step 6.3 |
| G10 Saturation | **Answered**: `0x200a2[1:0]` = clock mux (0 gated, 1 reference/bypass, 2 PHY PLL), `0x20078` = PLL reset (1 assert, 2 release, 0 normal); suspected causes: missing `0x800004cc` descriptors, short 3.5.12 wait, missing step 3.6 |
| G11 ACSM busy | **Answered**: ACSM enable `0x20031 = 1` (with `0x20022 = 300`, `0x20023 = byte[0x8000047e]`, wait) and clock dividers `0x90808`/`0x90813` |

## Follow-up questions after `991bb0f`

### H1 — Phase 0 branch on `byte[0x80000001] & 1`
Phase 0 calls it `MsgMisc[8]`, but `MsgMisc` is the byte at `0x01` and its
bit 0 is `MTESTEnable` (`1` on the reference and on our board). Is the branch
(`0x3f01a`, `0x1f01a`, `0x2001a`, `0x200aa`, `0x2f052` pulse) taken on the
reference board?

### H2 — Step 3.6 details
1. "Clear the active rank bit in `0x1f004 + rank`": which bit, and which
   `rank` index (absolute 0..3 or per channel)?
2. "Step delta matches `d5`": delta between which reads (`d0..d4` of
   consecutive steps `k`, per lane `l = 0..8`)? Is the match required on all
   lanes or on one?
3. Is `d5` read before or after the `0x01r0ac` pulses (it changes from
   `0x19a` to `0x41` during this step)?
4. If no `k` matches, what is written to `0x01r02d`?

### H3 — Host-side DMEM parameters
Who writes `halfword[0x8000040c] = 4` (pre-loaded `0`, "set to 4") and how
are `byte[0x80000b6e..0x80000b71]` derived from `EnabledDQsChA/B` and
`0x8000040c` (exact formula)?

### H4 — Phase 6.2 remaining
ACSM encoding of the ZQ/MPC commands in the burst and their position;
which register/bit is the "post-reset state bit" that selects
`0x20060 = 1`.

### H5 — `0x2f0a0` pulse
The written-CSR list gives `0x2f0a0`: `1 → delay(0x20) → 0`. In which phase
and step does it occur?

### H6 — ACSM enable vs. burst indices
The enable routine writes `0x20022 = 300` and `0x20023 = byte[0x8000047e]`,
while the burst uses `0x20022 = 0` and `0x20023 = (cursor >> 2) - 1`. In
which order do enable and burst run in step 6.1/6.2, and is the enable
issued before every ACSM run?

### H7 — Canary register choice
Phase 0 uses `0x9002e/0x9002f`, "or `0x90029/0x9002a` if
`byte[0x80000403] == 0`", and the DMEM table says `byte[0x80000403]` is
pre-loaded `0x00`. Which pair does the reference write?

### H8 — `0x20314` / `0x20315`
The ACSM dividers are `(0x20314 << 8) | 1 = 0x3b01` and
`(0x20315 << 8) | 1 = 0x8301`, but on our board `0x20314` and `0x20315` read
`0x0000` at PMU start (experiment 004). Who sets them to `0x3b`/`0x83`, and
when?

### Experiment 008 data for H2, H7 and a new question H9
- **H2 data:** after the step 3.6 broadcast setup, lane 0 of every rank reads
  `d0 = 0`, `d1 = 0`, `d2 ≈ 0x41`, `d3 ≈ 0x85`, `d4 ≈ 0xca` and
  `0x01r0d5 ≈ 0x43`, unchanged over the five `0x01r0ac` pulses. Is the
  selected `k` the first index where `d[k+1] − d[k]` is within 14 % of `d5`
  (here `k = 2`)? Which lanes take part?
- **H7 data:** with `byte[0x80000403] = 0` we wrote the canary to
  `0x90029/0x9002a`; `0x90029` reads back `0x145` (9 bits). Writing to the
  wrong pair would explain it — please confirm the pair.

### H9 — ACSM still busy after enable
Experiment 008 (PLL running, `T_ca = 0x86`): `0x90808 = 0x3601`,
`0x90813 = 0x7b01` (from `0x20314/0x20315 = 0x36/0x7b`), `0x9080b/c` masked
to `0xf`, `0x20022 = 300`, `0x20023 = byte[0x8000047e] = 0`, `0x20031 = 1`,
wait `delay_ps_or_clks(50000, 0x0f)`. `0x20021` reads `1` before, after the
enable and for 25,000 polls after `0x20020 = 1` (start 0, stop 1, all-zero
NOP slot). Phase 6.1 runs after step 3.7 with `0x200a2 = 2`, `0x200f8 = 0`
not yet written.
1. What does `0x20021` read in the reference just before and after
   `0x20031 = 1`?
2. Is any other write needed before the first ACSM run (e.g. `0x2002a`,
   `0x20041`, `0x200f8`, `0x20027`, a DFI/controller handshake)?
3. Is the busy flag active-high (`0` = idle)?
4. Experiment 008 run 2: `0x20021` reads `1` in every state we tried —
   `0x20031` 0 or 1, `0x20020` 0 or 1, after `0x200f8 = 0`, `0x2002a = 1`,
   the commit strobe, `0x20041 = 1`, `0x20060 = 3`, `0x20027 = 0x8000`, and
   with `0x200a2 = 1` or `2`. Window `0x20020+`: `0000 0001 012c 0000 … 0001
   (0x20028) … 083f 083f 081f 081f 083f 0001 (0x20031)`; `0x90800+`: `0000
   004d 0001 … 3601 7000 1300 000f 000f … 7b01 (0x90813)`. Which of these
   differ from the reference at the first ACSM start, and does the ACSM
   depend on a host-side condition (DDRC/DFI state, `0xc0080 = 7`)?


## Status after docsClean `19ab858` (2026-11-15)

| Follow-up | Status |
|---|---|
| H1 Phase 0 branch | **Answered, but conflicts with docsClean/05** (J1) |
| H2 Step 3.6 | **Answered**: rank-bit clear on `0x1f002 + rank` (`& ~chan_mask`), per lane `l = 0..8` read `d0..d4`, pulse `0x01r0ac`, read `d5`, first `k` with `d[k] > 0` and `|d[k+1] − d[k] − d5| ≤ 14 %`, else `5`; result in **`0x01r0ad`** (not `0x01r02d`) |
| H3 Rank counts | **Answered**: PMU sets `word[0x8000040c] = 4`, `word[0x80000410] = 2`; lane range `0..8`; rank bounds formula |
| H4 Phase 6.2 | **Mostly answered**: `0x20060 = 1` when `Misc[0]` (`byte[0x0d] & 1`); tINIT4/5 = 2 ms; routing writes `0x3f084`, `0x1f00a`, `0x2002a`, `0x20041`; ZQ `MPC` burst described but not its entry encoding (J2) |
| H5 `0x2f0a0` | **Answered**: channel-commit pulse at the end of 6.2 and in 6.3 |
| H6 ACSM enable | **Answered**: DevInit uses one-shot mode, `0x20031` stays `0` (continuous mode is for later stages) |
| H7 Canary pair | **Answered**: version decode `0xc00ee & 0xfff` → `byte[0x80000403] = 8..10` → pair `0x9002e/0x9002f`; `0x90029` is 9-bit |
| H8 `0x20314/5` | **Answered**: read-only hardware outputs, populated after steps 3.4/3.5 (`0x36–0x3b`, `0x7b–0x83`) |
| H9 ACSM busy | **Answered**: `0x20021` is **`ACSM_DONE`** (`1` = done); poll `while (0x20021 == 0)`. Our runs had in fact completed |

## Follow-up questions after `19ab858`

### J1 — Which byte is `MsgMisc`?
docsClean/07 (19ab858) says `MsgMisc` is `byte[0x80000000]` (`0x01` on the
reference) and `byte[0x80000001]` is a reserved byte (`0x00`). docsClean/05
places `MsgMisc` at offset `0x01`, and on our board the vendor SPL leaves
`byte[0] = 0x00`, `byte[1] = 0x01` (experiments 001, 006–008). Which offset
is right, and on the reference are the phase 0 branch (`byte[1] & 1`) and
the fast tINIT (`byte[1] & 2`) taken?

### J2 — ZQ `MPC` burst encoding
Step 6.2.5 describes "a 5-unit NOP, command `0x25` / `0x26` with
`OP = 0x86` and `cs = 0x0f` / `0`, and trailing 16-unit and 10-unit NOPs, or
command `0x19` with `OP = 0x86` followed by `delay_ps_or_clks(30000, 0x1e)`".
Please give the exact `hw[0..3]` of each entry (as for MRW-1/MRW-2), which
variant runs on the reference (and the condition), and how `cs = 0x0f` fits
the 2-bit chip-select field.

### J3 — Step 3.6 restores
Is `0x01f002 + rank` (channel bit cleared) restored at the end of step 3.6,
and is the `0x01r0ac` pulse issued once per lane (9 times per rank)?

### J3 data (experiment 009)
With the 19ab858 rule, lane 0 of every rank selects `k = 2`, but lanes 1–8
fall back to `5`, so `0x01r0ad` ends at `5`; the host table had left it at
`2` before DevInit. Do the lane-`l` captures live at
`0x01<r><l>d0..d4` (index `+ l << 8`, ARC `+ l * 0x200`) for `l = 1..8`, and
is the pulse/`d5` read per lane or once per rank?

### J4 — NOP units
How are "5-unit", "16-unit" and "10-unit" NOPs encoded when
`hw[3] = ((cycles & 7) << 12) | 0x0b00` holds only 3 bits?

## Request R1 — Reference training envelopes for quickboot (4800 and 6400 MT/s)

**Goal.** Let the clean team develop a free quickboot path and the training
stages one at a time, starting from a known-good PHY/DRAM state, without
running vendor firmware on its side. The data would be used only as
development and test fixtures, never shipped as the product's result.

**Please publish, as measurement data in `docsClean/`:**

1. **Complete training envelopes**, one per controller (PMU0 and PMU1), from
   full training (`SequenceCtrl = 0x125f`) on the reference board:
   - the `DDRT` envelope metadata (magic, type, `cs_num`, `data_rate`, CRC);
   - the full message block (`0x140` bytes) as left after training;
   - `phypara` (5170 halfwords, in the 69-segment serialization order);
   - ACSM SRAM (4096 halfwords at `0x41000`).
2. **Two data rates:** **6400 MT/s** and **4800 MT/s** (docsClean/15 §10
   says 4800 has no hardware validation yet).
3. **More than one cold boot per data rate** (for example three), so the
   run-to-run variation of every entry is visible, plus the board temperature
   if it is known.
4. **Board identification:** board model, DRAM part (`MT62F2G32D4DS`, 2
   ranks, x16 on our side), and whether it is the same unit as the other
   reference captures.
5. **The host message-block inputs used** (the pre-training values of
   `SequenceCtrl`, `HdtCtrl`, `MsgMisc`, `Misc`, MR shadows, `Pstate`, etc.),
   so we can tell host inputs from trained outputs.

**Interface facts needed to use them (PMU side of quickboot):**

6. With `SequenceCtrl = 1` and `Quickboot = 1`, how does the PMU apply the
   `phypara` image restored at DMEM `0x58200`: which CSRs, in which order, and
   at which point of DevInit (before phase 1, after step 3.5, …)? Which
   DevInit steps are skipped or changed when `Quickboot == 1` beyond the
   conditions already listed in docsClean/07 (step 3.3, phase 1
   `0x20060 = 2`, step 6.2)?
7. Does the PMU itself restore anything from the ACSM image, or is ACSM only
   restored by the host after the PMU stops (docsClean/11 step 9)?
8. The 1,420-byte quickboot DMEM table at `0x59622` (docsClean/11): does the
   PMU depend on it during quickboot, and if so what are its fields? If only
   the vendor quickboot firmware uses it, please say so.
9. What does the reference quickboot PMU run report on the mailbox (majors
   and stream IDs), and which `phypara` entries differ after a quickboot from
   the restored image (e.g. the volatile CSRs of docsClean/14)?

## Status after docsClean `8aa6257` (2026-11-15)

| Question | Status |
|---|---|
| J1 `MsgMisc` byte | **Answered**: `MsgMisc` is `byte[0x80000001]` (`0x01` on the reference), `byte[0x80000000]` is `Reserved00`. Phase 0 branch taken, fast tINIT not taken (200 µs / 2 ms), `MsgMisc[3]`/`[7]` also read from `byte[1]`. Our `dram_init` still tests `byte[0] & 0x80` — to fix |
| J2 ZQ `MPC` | **Answered**: Variant 1 on the reference (`byte[0x80000a80] == 1`, `MsgMisc[3] == 0`), 48 halfwords, `0x20023 = 11`: 5-unit NOP, `f870 0000 0000 0010 0306 0000 0000 0000`, 16-, 16-, 1-, 10-unit NOPs. `cs_mask & 3` goes in `hw0[15:14]`, `cs_mask & 2` sets `hw3` bit 4 |
| J3 Step 3.6 | **Answered**: no lane loop — one capture per rank (sub-block 0); the lane loop is exactly what produced our `k = 5`. New rule `2·d[k] ≥ d5`, `k = 0..4` with sentinel `d[5] = 0x3ff`. New gate register `0x01r057 + pstate` (bit 0, `ver ≥ 4`), per-rank latch + copy `0x01r0d6 → 0x01r0af`, broadcast restore. The `0x1f002 + rank` clear is **not** part of step 3.6 (rank-mux wrapper of later sweeps) |
| J4 NOP units | **Answered**: every ACSM entry is an 8-halfword pair; `r = ceil(cycles / div) − 1`, `hw3 = ((r & 7) << 12) | 0x0b00`, `hw7 = (r & 0xf8) << 7`; `r = 0` is all zeros. The Step 6.1 flush is a **4-unit NOP (`hw3 = 0x3b00`)** — we send a 1-unit (all-zero) one |
| R1 envelopes | **Partly answered** (see below) |

R1 progress in `8aa6257` (docsClean/09, /14):

- 6400 MT/s, both controllers: message-block inputs and trained outputs
  (VREF CA/DQ and the four eye margins per rank), `0x4e/0x4f` read-eye
  centers for all 36 lanes on DDR0 and DDR1, and a table of key calibrated
  CSRs (`0x01r0ad = 2`, `0x0100d5`, `0x2000a = 0x82/0x7f`, `0x20017`,
  `0x20060 = 1`, `0x90808/13 = 0x3b01/0x8301`, `0x0c0086 = 2`).
- DDR0 and DDR1 records are **not** identical (325 phypara, 938 ACSM
  halfwords differ).
- Seven 6400 runs (SPI cold boot, 3 × fan-cooled FDL, 3 × heated FDL):
  thermal drift ≤ 1 tap; **USB/FDL boot shifts the read-eye centers by
  about +19 taps, `TrainedVREFCA` `0x27 → 0x3f` and leaves
  `0x20011 = 0x006f`** (SPI: `0x000f`). Our bench uses FDL, so FDL runs are
  our baseline.
- Still missing: raw `phypara`/ACSM dumps, 4800 MT/s, host inputs of the FDL
  runs, and items 6–9 (PMU side of quickboot).

## Follow-up questions after `8aa6257`

### K1 — `0x20060` final value vs `Misc[0]`
docsClean/09 lists `Misc = 0x00` in the SPI envelope but `0x20060 = 1`
after training (`0 → 2 → 3 → 1`). Step 6.2 writes `1` only when
`Misc[0] == 1`. Which later stage writes `0x20060 = 1` when `Misc[0] == 0`?

### K2 — Why the FDL boot path shifts training
With the FDL path, `0x20011` stays `0x006f`, the read eye moves +19 taps and
`TrainedVREFCA` becomes `0x3f` (the top of the range?). Which host input or
SPL step differs between the two paths (message block, pre-training table,
`0xc0080`/`0xc0086` sequence)? Is `0x20011 = 0x006f` the value the PMU
restores from `0x8000042a`, and why does the SPI path keep `0x000f`? Is the
FDL result considered good, or is `0x3f` a saturated, failing VREF search?

### K3 — Step 3.6 per-rank latch wait
The per-rank wait is `((CSR[0x01r014 + pstate] << 1) & 0x01fe) * 160 + 160`
DFI clocks. Please confirm the reference value of `0x01r014 + pstate` (so the
wait is known in µs), and whether `pstate` here is the P-state index (`0`) or
the `Pstate` byte (`0x30`).

### K4 — `0x0c0086` after DevInit
docsClean/14 says `0xc0086 = 3` after DevInit and `2` after full training.
May the PMU read it (ARC `0x9018010c`) as a self-check at the end of
DevInit, or is it only meaningful from the host?

### K5 — Remaining R1 items
Raw per-controller `phypara` and ACSM dumps (6400 and 4800, SPI and FDL
paths), and items 6–9 of R1 (how the PMU applies `phypara` with
`Quickboot = 1`).

### Experiment 010 data (8aa6257 applied)

With step 3.6 once per rank, the 8-halfword NOP pairs, the 4-unit flush and
the ZQ `MPC` variant 1, DevInit completes on both PHYs: `0x01r0ad = 2` on
all eight ranks (`d = {0, 0, 0x41, 0x85, 0xca}`, `d5 = 0x42..0x45`), the
48-halfword ZQ burst reads done after 3 polls, `T_ca = 0x86/0x85`.

### L1 — `0xc0086` after DevInit
docsClean/14 says `0xc0086 = 3` after DevInit. Our PMU reads `0x0001` at
the end of DevInit on both PHYs (before the host stops the PMU). Is `3`
reached only after the PMU halts (host-side value), or is a bit missing
(bit 1 = DRAM initialised?) — and which step sets it?

### L2 — `0x01r00f + pstate` after step 3.6
After the broadcast restore our `0x01r00f` ends at `0x1004`; experiment
009, which restored the saved value, left `0x1006`. Which value does the
reference `phypara` hold for `0x01r00f`, and should bit 1 be restored after
step 3.6?

### L3 — `0x01r0af` reference value
Our `0x01r0af` (copy of `0x01r0d6`) reads `0x3b`–`0x3f`. What does the
reference envelope hold for `0x0100af`–`0x0130af` on DDR0 and DDR1?

## Status after docsClean `6e0642a` (2026-11-15)

| Question | Status |
|---|---|
| K1 `0x20060` | **Answered**: the PMU never writes `1` with `Misc == 0`; final `0x20060 = 3` in both SPI and FDL captures (docsClean/09 corrected). Matches experiment 010 |
| K2 FDL shift | **Partly answered**: `0x20011 = 0x006f` is the Step 6.3 restore from `0x8000042a`; `TrainedVREFCA = 0x3f` on all four ranks in FDL is **upper-rail saturation** of the CA VREF search (training still completes). SPI and FDL are two operating points; never compare across them. Which host input causes the shift is still not stated |
| K3 latch wait | **Answered**: `pstate` = P-state index `0`; `0x01r014 = 0x3232` → 16,160 DFI clocks (20.2 µs) |
| K4 / L1 `0xc0086` | **Answered**: host-side ECC control written `1` by the host pre-training table; the PMU never touches it. Our `0x0001` is correct, not a self-check |
| K5 / R1 dumps | **Partly answered**: `appendix-reference-envelope.md` publishes the complete 6400 MT/s SPI-boot envelope (header, both message blocks, both `phypara`, both ACSM images) with fixture reconstruction instructions (CRC `0xa16d989b` zero-padded). Still missing: FDL-path envelope, 4800 MT/s, how the `lp5_quickboot` PMU image applies `phypara` (docsClean/15 §7: not analysed) |
| L2 `0x01r00f` | **Answered**: Step 3.6 leaves `0x1084` (from seed `0x1086`; `0x1004` from `0x1006`, as ours); the host post-training table then writes `0x01r00f = 0x1089`, `0x01r057 = 1` |
| L3 `0x01r0af` | **Answered**: `0x38–0x3b` (SPI), `0x3a–0x40` (FDL). Ours `0x3b–0x3f` (FDL) is in range |

New facts that change our firmware:

- **Step 6.3** also writes `0x2006e = 0` and, when `Quickboot == 0`,
  restores `0x20011` from `0x8000042a`, writes `0x20072/0x20073 =
  CsPresentChA/B` and refreshes `0x90808/0x90813`. Experiment 010 ends with
  `0x20011 = 0x000f`, so our restore is missing.
- Our pre-training seed for `0x01r00f` is `0x1006`; the reference host table
  writes `0x1086` (bit 7) at 6400 — a host-table difference to check in the
  SPL.

## Follow-up questions after `6e0642a`

### M1 — Why the SPI envelope holds `0x20011 = 0x000f`
If Step 6.3 always restores `0x006f` when `Quickboot == 0`, how can the SPI
cold-boot envelope hold `0x000f`? Was the factory envelope written by a
different SPL/firmware version, or after a quickboot (where Step 6.3 skips
the restore)? This also bears on whether the SPI envelope is a valid
quickboot fixture for an FDL-staged boot.

### M2 — Host input behind the FDL operating point
Which host-side difference between SPI and FDL boot (message block, a
pre-training table entry such as `0x01r00f = 0x1086` vs `0x1006`,
`0xc0080`/`0xc0086`, clocks) moves the read eye +19 taps and saturates CA
VREF? Our SPL writes `0x01r00f = 0x1006` before the PMU starts.

### M3 — Restoring a full-training result without the quickboot PMU image
Since the `lp5_quickboot` image is not analysed: is it valid for the host to
run our DevInit (`SequenceCtrl = 1`, `Quickboot = 0`) and then write the
5,170 `phypara` entries directly to the PHY CSRs in segment order, followed
by the ACSM image and the host post-training table? Are there `phypara`
entries that must not be written from the host (status, strobes, read-only
registers such as `0x20314/0x20315`) or an order constraint?

### Experiment 011 data for M3

Free DevInit (`SequenceCtrl = 1`, `Quickboot = 0`, trained VREF/DFE/DCA in
the MR shadows) + host writes of the 5,170 reference `phypara` values to the
CSRs in serialization order (skipping `0xc0086`) + ACSM restore + the
post-PMU steps of `init_snps_ddrc_quick()` + normal DDRC activation: in one
boot the 16 GiB sampled memory test and `test_pattern` pass with zero
errors; in another, ~19 % of the words read the value of the address
`+0x100`. Same board unit as the reference capture; our boot is FDL, the
fixture is the SPI capture.

### M4 — Run-to-run failure with a `+0x100` offset
Does a `+0x100`-byte offset (reading the neighbouring 256-byte block)
point to a known misalignment (read latency / MRL, RxEn, write latency,
channel or rank interleave) when a restored result does not match the
current boot? Which `phypara` entries are boot-specific and must come from
the current DevInit instead of the saved result (e.g. `0x2000a`, `0x20017`,
`0x20187`, `0x01r0ad`, `0x90808/13`, PLL/period-related registers)?

Run 3 (63 boot-specific registers kept from our DevInit): 7.3 % of the
words wrong, all on data bits 16–23 (one byte lane, mostly `0xff`), stable
on re-read. Overall 1 pass in 3 boots.

### M5 — USB/FDL reference envelope
Since this board (same unit as the reference capture) boots via USB/FDL on
our bench, and docsClean/14 shows FDL is a different operating point, please
publish one full-training envelope captured through the FDL path (as for
`C1`–`C3`), in the same appendix format. With it we can tell a
restore-procedure problem from an operating-point mismatch.

## Status after docsClean `4b64572` (2026-11-16)

| Question | Status |
|---|---|
| M1 SPI `0x20011 = 0x000f` | **Answered (inferred)**: all 15 clean full-training FDL captures hold `0x006f` (Step 6.3 restore). The SPI fixture's `0x000f` comes from an older firmware/SPL revision or from a snapshot saved after a quickboot cycle (Step 6.3 skips the restore when `Quickboot == 1`) |
| M2 FDL operating point | **Answered**: the `+19`-tap read-eye shift in `C1`–`C3`/`H1`–`H3` was a `120 Ω` RX ODT override (`0x010048/4a/4c/4d = 0x0800`), not the FDL path and not temperature. With the default `60 Ω` (`0x0c00`), FDL runs `E1`–`K3` give medians `61`–`63` taps, the same as SPI. FDL vs SPI differences that remain: `TrainedVREFCA = 0x3f`, `0xc0086 = 1`, `0x030001 = 0x0004/0x0000`, `0x01r0af` `0x3a`–`0x40` |
| M3 host-side restore | **Answered (inferred, docsClean/11)**: three groups. (1) keep live: `0x90808/13` (recompute from `0x20314/15`), `0x2000a`, `0x20017`, `0x20187`, `0x20011`, `0xc0086`; (2) never write: `0x20020/27/28/2a/31/41/60/78`; (3) trained delays (`0x01rl4e/4f`, `0x01r0ad/0af/00f/014/057`) only from an envelope with the same RX ODT and boot path, with the commit triad (`0x20028 = 1`, `0x2f0a5 = 1`, `0x2f077 = 0`) after each group |
| M4 `+0x100` / byte lane | **Partly answered**: docsClean/14 troubleshooting lists the causes: an envelope from another boot path or ODT, stale `0x90808/13`, `0x01r00f` without bit 7, runtime CSRs re-written without the commit triad. Experiment 011 did three of these: SPI fixture on an FDL boot, wrote the group-2 CSRs and `0x20011`, no commit triad. Run 3 also kept `0x01r0ad/0af` live, which group 3 says must come from the envelope |
| M5 FDL envelope | **Answered**: nine complete 6400 MT/s FDL envelopes (`E1`–`E3`, `G1`–`G3`, `K1`–`K3`, `60 Ω`), same appendix format, each with its own CRC (`E1` = `0xfa1e9f98`) |
| R1 remaining | Still missing: 4800 MT/s, and how the `lp5_quickboot` PMU image applies `phypara` |
| `0x01r00f` seed | **New**: docsClean/04 says the host must seed `0x01r00f = 0x1086` (bit 7 set). The vendor host table already writes `0x1086`; our `0x1004` comes from our own Step 3.5 write (see N1) |

## Follow-up questions after `4b64572`

### N1 — Step 3.5 mask on `0x01r00f`
docsClean/07 Step 3.5 writes `(u_0f & 0xff78) | 0x0006` to broadcast
`0x01f00f + pstate`. `0xff78` clears bit 7, so a `0x1086` seed becomes
`0x1006`, and Step 3.6 then leaves `0x1004`; that is what experiment 010
reads. The same chapter (Step 3.6 lifecycle) and docsClean/04 say the value
after Step 3.6 is `0x1084`, which needs bit 7 kept. Which one is right: is
the Step 3.5 mask `0xfff8` (or `0xfff0`), or does something after Step 3.5
set bit 7 again?

### N2 — Commit triad granularity
docsClean/11 says to issue `0x20028 = 1`, `0x2f0a5 = 1`, `0x2f077 = 0`
"after writing each segment group". Is a segment group one entry of the
saved `phypara` group table (the order in which `phypara` is serialized),
or one CSR block (`0x01rl..`, `0x02...`, `0x09...`)? Is the order of the
three writes significant, and is a wait needed between them?

### N3 — Live values of group 2 after DevInit
The blocklist `0x20020/27/28/2a/31/41/60/78` is skipped on restore. Should
these keep the values DevInit leaves (for example `0x20060 = 3`), or does
the host need to set any of them before DDRC activation?

### N4 — `0x01r0ad`/`0x01r0af` from the envelope vs Step 3.6
Our DevInit Step 3.6 writes `0x01r0ad` (`k = 2`) and `0x01r0af` (from
`0x01r0d6`) every boot. docsClean/11 puts both in group 3 (restore from a
matching envelope). Confirm that the envelope values overwrite the ones
Step 3.6 computed in the current boot.

### Experiment 012 data (4b64572 restore rules, all FDL envelopes)
Free DevInit, then host restore of each `appendix-reference-envelope-fdl-*.md`
per docsClean/11 (live group 1, `0x90808/13` recomputed, group 2 skipped,
commit triad after each of the 69 `phypara` groups), ACSM image, DDRC
activation, 16 GiB sampled memory test. Ten boots (E1 twice, E2–K3 once):
**3 clean** (E1, K1, K3); the others fail on byte lane 1 (bits 8–15:
the lane returns the byte of another word, e.g. `0x…300` reads `0x…000`,
a burst off), on byte lane 2 (bits 16–23: `0xff`, `0x00` or one bit
flipped), or both. Bytes 0 and 3 never fail. DevInit outputs
(`0x20011 = 0x006f`, `0x20060 = 3`, Step 3.6 `d0`–`d5`, `0x01r0af`) are the
same in passing and failing boots; the result does not follow the
envelope or how close `0x2000a`/`0x90813` are to it.

### N5 — What re-aligns a restored result on each boot
With a matching FDL envelope and the docsClean/11 rules, the host restore
passes in 3 of 10 boots, with identical DevInit outputs, and the failures
are per byte lane on the read path (a burst off, or `0xff`). What does
the `lp5_quickboot` PMU image (or the host, in `init_snps_ddrc_quick`) do
after loading `phypara` that a plain host restore misses? For example: a
read-latency / RxEn (DQS gating) or write-leveling re-alignment, a DLL or
FIFO pointer reset (`0x20037` bit 6 is cleared; are other bits or
registers involved?), a PHY-side DFI init/handshake, or MR writes that must
follow the restore (MR12/14/15/24/30 from the trained values: does the
ACSM image do this, and must it be run after the restore?). Is there an
observable status that tells, before DDRC activation, whether the restore
took? Which `phypara` entries hold the per-lane coarse read timing (RxEn /
DQS gating coarse delay, read latency) and do they depend on a per-boot
clock phase (for example the DFI 1:4 phase between the PHY and the DRAM
clock) that the quickboot path measures again?

## Status after docsClean `23ce4af` (2026-11-16)

| Question | Status |
|---|---|
| N1 Step 3.5 mask | **Answered**: `& 0xff78 \| 0x0006` is intentional; `0x01r00f` goes `0x1086 → 0x1006 → 0x1004` in DevInit, and the host post-training table writes `0x1089`. Our firmware (`0x1004` at the end) is correct |
| N2 commit triad | **Answered**: strict order `0x20028 = 1 → 0x2f0a5 = 1 → 0x2f077 = 0`, no wait between the stores (any settle delay comes after). One triad per logical CSR block (`0x01`, `0x02`, `0x03`, `0x07`, `0x09`, `0x0c`, `0x0d`), not per serialization segment. Experiment 012 issued it after each of the 69 segments |
| N3 group 2 after DevInit | **Answered**: keep the DevInit exit values (`0x20020 = 0`, `0x20027 = 0`, `0x20028 = 1`, `0x2002a = 1`, `0x20031 = 0`, `0x20041 = 0`, `0x20060 = 3`, `0x20078 = 0`); DDRC activation needs no change. Matches experiment 012 |
| N4 `0x01r0ad/0af` | **Answered, reversing 4b64572**: keep both live from Step 3.6 (`0x01r0af` is a live calibration readout). Experiment 012 overwrote them from the envelope |
| N5 per-boot re-alignment | **Answered (inferred)**: a host-only restore cannot replace quickboot. Only the `lp5_quickboot` PMU image (message at `0x58000`, `phypara` at DMEM `0x58200`, extra table at `0x59622`) re-aligns RxEn / DQS gating, resets the DLL / FIFO pointers (no host CSR for that) and runs the PHY-side DFI handshake. Without it, ~3 in 10 boots work by luck, with the lane 1 word offset and lane 2 `0xff` we saw. How that image does it is **not analysed** in docsClean (docsClean/11, /15) |

Consequence: experiments 011/012 have reached their limit; the corrections
from N2/N4 would not change the result. A working quickboot needs our own
quickboot PMU image, which needs the re-alignment specified at register
level (O1), or full training (the training stages, still unspecified).

## Follow-up questions after `23ce4af`

### O1 — Quickboot re-alignment at register level
For a free quickboot PMU image we need what `lp5_quickboot` does after
DevInit, at the level of docsClean/07: which CSRs it writes from the
`phypara` at `0x58200` (all 5,170 in serialization order, or a subset),
then the RxEn / DQS gating alignment, the DLL / FIFO pointer reset and the
DFI handshake (CSRs, values, order, waits, completion polls). Can this be
described from observation (register traces at quickboot completion, as was
done for DevInit), without analysing the image?

### O2 — The 710-halfword table at DMEM `0x59622`
What does the quickboot extra table at DMEM `0x59622` (`ARC 0x80002c44`)
contain, where does the host get it (fixed data, derived from the message
block, or part of the envelope), and is it needed if the re-alignment is
done by our own code?

### O3 — Re-alignment through a full-training stage
Would running a single training stage after the host restore (for example
the RxEn / DQS gate training step of the full firmware, seeded with the
saved delays) give the same per-boot re-alignment as quickboot? If yes,
which `SequenceCtrl` bit, and what does that stage do at register level?
That stage would be the first one we need for full training anyway.

## Status after docsClean `1e22967` (2026-11-16)

| Question | Status |
|---|---|
| O1 quickboot at register level | **Mostly answered** (docsClean/11, "Observed: quickboot PMU internal execution sequence"): Phase 0 (`0x2f052` commit pulse, canary, QBPll); `phypara` Pass 1 (per-rank `0x01r0a3/56/d9/80..8c/0e`, CA `0x06015a/5c`, `0x060120..2c`, group `0x02` list, `0x0908ff`, `0x0c00f0..ff`, `0xc0086`); Pass 2 (CA `0x0300xx` per lane, DQ `0x0100xx` with a 47-halfword per-lane stride, 36 of them not enumerated); startup script (`0x2006e = 1`, `0x70060 = 0`, `0x70011 = 0`), `0x2008b`, `0x20072/73`, DQ block reset; DRAM reset / clock switch / MRW with trained MR shadows, MR6/MR7/MR40; **DLL/clock recalibration**; Pass 3 (`0x20088..8c`, `0x2004a..4c`, `0x0300xx`, `0x90803..1f`, `0x90903..38`, `0x9001d..2d`, `0x90701..08`, `0x01rl4e..51`, margins), completion `0x07` |
| O2 table at `0x5aa00` | **Answered**: the extra table is at `0x5aa00` (not `0x59622`); it is fixed firmware data shipped with the quickboot image, not part of the envelope. Only three fields are used: canary at `0x1c`, `phypara` cursor at `0x78` (= `0x80000400`), and a 3-record startup script at `0xc8`. A free image needs none of it as data |
| O3 one training stage | **Answered: no.** Quickboot skips all training sweeps; `SequenceCtrl = 7` (DevInit + WrLvl + RxEn) is not equivalent. The re-alignment is the DLL/clock recalibration followed by Pass 3 |

The per-boot re-alignment (docsClean/11 step 6), after the MRW burst:
`delay(0, 0x40)`; `0x2f310 = 1`; `0x2f0f8 = 1`; `u = 0x20049 & 0x01f0`;
`0x2f049 = u | 0x0400`; `delay(1000)`; `0x2f0e0 = 1`; `delay(1000000)`;
`0x2f049 = u | 0x0200`; `0x2f0c3 = 1`; `0x2f0e0 = 0`;
`0x2004e + pstate = 0x200cf & 0x1f`; pulse `0x9f028` or `0x9f02d` (by
hardware variant); `0x2f009 + pstate` = the `0x20009` value saved at start.
Only **then** Pass 3 writes `0x90808/13` and `0x01rl4e..51`. Experiments
011/012 wrote them without this recalibration.

## Follow-up questions after `1e22967`

### P1 — Delay units in the DLL recalibration
Are `delay(1000)` and `delay(1000000)` in step 6 `delay_ps_or_clks(ps, 0)`
(1 ns and 1 µs) or `delay_dfi_clks(n)`? Same question for `delay(0, 0x40)`
(`delay_ps_or_clks(0, 0x40)` = 2048 DFI clocks with the multiplier?) and
the `delay(4)` / `delay(0x1f)` / `delay(10)` in steps 0 and 5. Is a longer
wait than specified harmless for the DLL calibration?

### P2 — `0x9f028` vs `0x9f02d`
Which of the two pulses applies to the K3 (PHY version code `8`–`10` from
`0xc00ee`)? What are the pulse width and the value written back (`1 → 0`)?

### P3 — Completion of the recalibration
Is there a status to poll after `0x2f0c3 = 1` (DLL lock or calibration
done), or is the fixed `delay(1000000)` the only wait? What does
`0x200cf & 0x1f` hold, and what range is expected at 6400 MT/s?

### P4 — Pass 1/2 vs DevInit with `Quickboot = 0`
Our free path runs a full DevInit (`Quickboot = 0`, with the `tINIT`
waits). If we then restore Pass 1 and Pass 2 entries, run step 6, and
restore Pass 3 (all from the host, or from our own PMU code), is the order
"DevInit → Pass 1/2 → step 6 → Pass 3" valid, or must Pass 1/2 come
before the DRAM reset and MRW, as in quickboot?

## Status after docsClean `c6fdd29` (2026-11-16)

| Question | Status |
|---|---|
| P1 delay units | **Answered**: the same two helpers as DevInit. `0x2f052` pulse `delay_dfi_clks(10)`; clock switch `delay_dfi_clks(4)` / `(0x1f)`; DQ reset `delay_ps_or_clks(130000000, 0)` = 130 µs; step 6: `delay_ps_or_clks(0, 0x40)` = 65 ticks (quickboot clears the `32×` multiplier flag before MRW), then `1 ns` and `1 µs` (`delay_ps_or_clks(1000, 0)`, `(1000000, 0)`). Longer waits do not break the protocol (not bench-validated) |
| P2 `0x9f028` / `0x9f02d` | **Answered**: K3 (version `8`–`10`) writes `0x9f02d = 1` as a level, never cleared; `0x9f028` is for version `0` only. Neither is in `phypara` |
| P3 recalibration done | **Answered**: nothing is polled after `0x2f0c3 = 1`; `0x2004e + pstate = 0x200cf & 0x1f` is copied without a check (`0x0c` DDR0, `0x0d` DDR1 in the 6400 captures; `0x200cf` is not in `phypara`) |
| P4 order | **Answered: not valid.** DevInit with `Quickboot = 0` runs DRAM reset, `tINIT` and the MRW/ACSM bursts on an untrained PHY. Pass 1 and Pass 2 must come **before** DQ reset, DRAM reset, clock switch and MRW; only Pass 3 comes after step 6 |

Plan this allows (experiment 013, host-assisted quickboot with our firmware):
1. host: pre-training tables, then Pass 1/2 CSRs from the envelope (all
   `phypara` entries except the Pass 3 set, the group-2 blocklist and the
   live group), before the PMU starts;
2. message block with `Quickboot = 1`, `SequenceCtrl = 1`, trained MR
   shadows; our DevInit takes its `Quickboot != 0` branches (no `tINIT`
   wait, no Step 3.3/6.3 save-restore);
3. firmware, `Quickboot != 0` only: step 6 DLL/clock recalibration after
   the MRW burst;
4. host after the PMU halts: Pass 3 CSRs from the envelope, `0x20037 &=
   ~BIT6`, ACSM image, DDRC activation.

## Follow-up questions after `c6fdd29`

### Q1 — Pass 3 membership by CSR
To split the host-serialized `phypara` (ordered by its 69 groups) into
"before PMU" and "after step 6", we classify by CSR: Pass 3 = `0x20088`,
`0x20089`, `0x2008a`, `0x2008c`, `0x2004a..4c`, `0x90803..1f`,
`0x90903..38`, `0x9001d..2d`, `0x90701..08`, `0x01rl4e..51`, and the
`0x0300xx` entries named "CA group" in Pass 3. Which `0x03xxxx` entries
belong to Pass 3 and which to Pass 2 (`0x30001 + (ch << 11) + (x << 20) +
(lane << 8)`, `0x30002/05/06/08`)? Is anything else Pass 3?

### Q2 — Quickboot branches inside DevInit
docsClean/07 documents the `Quickboot != 0` branches of DevInit. Does the
quickboot image follow the same Step 3.1–6.3 sequence with those branches
(so our DevInit with `Quickboot = 1`, plus step 6, matches it), or does it
differ beyond what docsClean/11 lists (e.g. Step 3.6 per-rank DQ
calibration: does quickboot run it, and does it overwrite the restored
`0x01r0ad`/`0x01r0af`)?

### Q3 — Pass 1 entries that DevInit also writes
Pass 1 restores `0x01r0a3`, `0x020090`, `0x020200`, `0x020300..27` and
others that DevInit itself writes (masks, DQ block reset). In quickboot,
DevInit-like steps run after Pass 1: do they overwrite these with their
own values (as with `0x01r0a3 &= 0x000c`), so the Pass 1 value only
matters where DevInit reads it back?

## Status after docsClean `29839be` (2026-11-16)

| Question | Status |
|---|---|
| Q1 Pass 3 membership | **Answered, partition corrected**. Pass 1: per-rank `0x01r0a3/56/d9/80..8c/0e`, **`0x01r0ad/0af` from the envelope**, RX ODT `0x010048/4a/4b`, **`0x01rl4e..51`** (9 lanes), CA `0x06015a/5c`, `0x060120..2c` (+ `0x061dde`), 33 `0x03xxxx` bases (`0x03002e..53`, `90..96`, `ad/ae`, `330`, `eef`), group `0x02` list, `0x0908ff`, `0x0c00f0..ff`, `0xc0086`. Pass 2: 5 CA bases (`0x30001` per lane, `0x30002/05/06/08`) and per-lane DQ `0x0100xx` (47 halfwords per lane, 11 named). Pass 3: the rest, 384 base CSRs over groups `0x00`–`0x0c` (`0x00000`; 71 in `0x010001..eb` incl. `0x01004c/4d`; 61 in `0x020000..0x020311`; 28 in `0x030000..e9`; 37 in `0x070011..d7`; 144 in `0x09001c..0x090c1f`; 41 in `0x0c0000..0x0c0121`) |
| Q2 DevInit with `Quickboot = 1` | **Answered: not equivalent.** The quickboot image is a standalone program, not the Step 3.1–6.3 dispatcher; it **never runs Step 3.6** (`0x01r0d5` unreferenced) and does not mask `0x01r0a3`. Our DevInit with `Quickboot = 1` would run Step 3.6 and overwrite `0x01r0ad/0af` |
| Q3 Pass 1 entries overwritten | **Answered**: Steps 4–5 overwrite `0x20049`, `0x20200`, `0x20303`, `0x200a2`, `0x20078`, `0x200f8`, `0x200c3`, `0x200e0..e2`; everything else from Pass 1 (`0x01r0a3`, `0x01rl4e..51`, `0x01r0ad/0af`, `0x06xxxx`, …, `0xc0086`) survives to completion |

Consequence for experiment 013: a free quickboot must be its own PMU
program (or a separate entry in ours) with the docsClean/11 step list:
Phase 0, Pass 1, Pass 2, startup script, `0x2008b`/`0x20072/73`, DQ block
reset, DRAM reset / clock switch / MRW with trained shadows and
MR6/MR7/MR40, step 6 DLL recalibration, Pass 3. The passes can be done by
the host (Pass 1/2 before the PMU starts, Pass 3 after it halts) if the
PMU program is only the hardware part. Blocking detail: which `0x0100xx`
entries are Pass 2 (before) and which are Pass 3 (after) (R1).

## Follow-up questions after `29839be`

### R1 — Group `0x01` per-lane entries: Pass 2 or Pass 3
Pass 2 restores 47 halfwords per DQ lane (`0x010028, 5c, 5e, 60, 62, 64,
66, 2a, 15, 20, 5a` named, 36 not enumerated), and Pass 3 restores 71
group-`0x01` bases in `0x010001..0x0100eb`. Please list the group-`0x01`
bases of each pass, or at least the 36 Pass 2 ones, so the host can split
its serialized `phypara` (ordered by the 69 groups of `ddrphy_reg_groups`)
by CSR identity.

### R2 — Writing Pass 3 CSRs early as well
If a host or firmware writes every saved entry before DRAM reset and then
writes the Pass 3 set again after step 6, does the early write of a Pass 3
CSR (for example `0x90808/13`, `0x01004c/4d`, the `0x0909xx` block) harm
the DRAM reset, MRW or DLL recalibration? That would let us run 013 before
R1 is answered.

### R3 — Steps 4–5 vs DevInit Steps 3.4–3.5
Does the quickboot Steps 4–5 sequence (DQ block reset, two-branch DRAM
reset, clock enable/switch) match DevInit Steps 3.4–3.5 apart from the
listed differences (no `0x01r0a3` mask, no `tINIT`)? In particular: does
quickboot do the QBPll programming and the 400 µs PLL lock wait
(Step 3.5.12, `0x20078 = 2`, `0x200a2 = 2`), the period calibration of
Step 3.7 (`0x2000a`, `0x20187`, frequency buckets), and the Step 6.1 ACSM
setup (dividers, NOP flush) before MRW?

## Status after docsClean `066c550` (2026-11-16)

| Question | Status |
|---|---|
| R1 group `0x01` split | **Answered**: Pass 2 = 30 offsets (`0x10`–`0x13`, `0x15`–`0x16`, `0x20`–`0x21`, `0x24`–`0x2b`, `0x5a`–`0x67`; the 36 unnamed halfwords are the per-lane `WrDq` delays `0x10..13`, `0x24..27`); Pass 1 = 45 bases (`0x00, 03, 04, 06, 0c, 14, 2e, 30, 33, 35, 38, 3a..3c, 3e, 40, 42, 43, 48, 4a, 4b, 4e..51, 56, 57, 80..87, a3, a5, ad, af, d0..d4, d9`); Pass 3 = 71 bases (`0x01, 02, 05, 07, 09..0b, 0f, 17, 18, 1a, 1c..1f, 2f, 36, 37, 39, 3d, 44, 45, 4c, 4d, 68..6f, 72, 75, 89..8c, 8e, 91..97, 9e, a2, a4, a6..a8, aa, ac, ae, b0..b5, b9..bb, be, da, de, e8..eb`); other offsets are not restored. Pass 1 and Pass 2 are fully specified; only the Pass 3 serialization order is open |
| R2 early Pass 3 writes | **Answered: benign.** DRAM reset, MRW and step 6 overwrite no Pass 3 CSR; only `0x90808/13` must be re-applied (recomputed from `0x20314/15`) after step 6 |
| R3 Steps 4–5 vs DevInit | **Answered**: quickboot does **no period calibration** (`0x2000a/12/17` come from Pass 1, `0x20187` is unreferenced) and no Step 3.6; Step 5 includes the `0x20078 = 2`, `0x200a2 = 2` + `delay(0, 10000)` PLL lock wait; MRW runs with whatever ACSM dividers are present (Pass 3 restores `0x90808/13` only later) |

Experiment 013 is now fully specified (host-assisted quickboot):
1. host, before the PMU: pre-training tables, then every saved `phypara`
   entry except the group-2 blocklist and `UCCLK`/`0xd0xxx` (Pass 1 + 2,
   and Pass 3 early, which R2 allows);
2. message block from the envelope with `Quickboot = 1`, `SequenceCtrl =
   1`, trained MR shadows;
3. PMU, a new `Quickboot != 0` path in our firmware following
   docsClean/11 (not the DevInit dispatcher): Phase 0, startup script,
   `0x2008b`/`0x20072/73` without the `0x01r0a3` mask, DQ block reset,
   Step 5 DRAM reset / clock / PLL lock wait, no `tINIT`, MRW with MR6/MR7/
   MR40, step 6 DLL recalibration (`0x9f02d = 1`);
4. host after the halt: `0x90808/13` from `0x20314/15`, `0x20037 &=
   ~BIT6`, ACSM image, DDRC activation, memory test.

### Experiment 013 data (host-assisted quickboot, envelope E1)
Host writes the saved `phypara` before the PMU (quickboot Pass 1/2/3
partition of docsClean/11, commit triad per block), `0x20090 = 1`,
`0x20060 = 3`; message `Quickboot = 1`; our firmware runs phase 0, the
startup script, DQ block reset, Step 3.5 DRAM reset / PLL with lock wait,
Step 6.1 flush, the 18-MR burst with trained shadows (no MR6/MR7/MR40, no
ZQ), and step 6 DLL recalibration; host re-writes Pass 3 and
`0x90808/13`, ACSM image, DDRC activation. Two boots, identical: lower
8 GiB **clean**; upper 8 GiB every word wrong, reading the value written
8 bytes earlier with the first two words of each 64-byte block `0`, all
byte lanes alike, stable on re-read. `0x200cf` reads `0x1f` after step 6
on both PHYs (reference `0x2004e = 0x0c`/`0x0d`).

## Follow-up questions after experiment 013

### S1 — MR6 / MR7 / MR40 writes in quickboot step 5
Please give the exact extra mode-register writes of quickboot step 5, per
channel and rank: the MR7 written before them ("explicit MR7"), which
opcode bits are cleared and set, and the MR6 values ("`0x22, 0x40` and
`<byte> | 2`": which byte?), MR40 = `0x02`, MR7 = `0x1e`; their order
relative to the 18-MR burst, the chip-select of each, and the NOP spacing.
Do any of them set rank-specific read/write latency, WCK or DQ settings
that would explain a one-beat shift on the second rank?

### S2 — `0x200cf` after the DLL recalibration
Our step 6 reads `0x200cf = 0x1f` (saturated) on both PHYs in every boot;
the reference ends with `0x2004e = 0x0c`/`0x0d`. Does `0x1f` mean the
calibration did not run (a missing precondition: clock source, `0x2f310`/
`0x2f0f8` meaning, a wait before reading), and is `0x200cf` read at the
right moment (after `0x2f0c3 = 1` and `0x2f0e0 = 0`)?

### S3 — Rank-1-only one-beat shift
With the lower 8 GiB clean, the upper 8 GiB (our reading: `cs1` of both
channels) returns data shifted by one 8-byte beat with zeros at the start
of each 64-byte block, deterministically. Which quickboot or host step sets
per-rank timing that we may be missing (for example per-rank read latency
or WCK2CK alignment CSRs, the ACSM image restore, a DDRC rank register, or
`0x2007a/7e`, `0x20042/44` of DevInit Step 6.3, which our quickboot path
does not run)? Is the upper 8 GiB indeed `cs1` in the reference address
map?

### Experiment 013, runs 3–5 (answers S3)
The one-beat shift on the upper 8 GiB came from `0x01r00d` (r = 0..3): it
is the rank-1 partner of the Pass 1 write-leveling delay `0x01r00c`, it is
in the saved `phypara` (`0x97`–`0x9c` in E1), and it is in none of the
three group-`0x01` lists of docsClean/11. Its reset value is `0x0000`.
With the host also writing it before the PMU, the 16 GiB memory test is
clean in 3 of 3 boots. S1 (MR6/MR7/MR40) and S2 (`0x200cf = 0x1f`) stay
open but do not prevent a clean test.

### T1 — `0x01r00d` and the other unlisted group-`0x01` entries
docsClean/11 Pass 1 lists `0x0c` but not `0x0d`. The saved `phypara` also
holds `0x01r019`, `0x01r01b`, `0x01r022`, `0x01r023` (all `0x001f`, equal to
their reset value) that are in no pass list. Does quickboot restore
`0x01r00d` (in which pass), and are the other four really not restored?

### Experiment 014 data
With the boot continued after the clean memory test of experiment 013,
U-Boot relocates and runs on the DRAM (`DRAM: 16 GiB`), and 52 MB (initrd,
DTB, kernel) loaded over fastboot read back with matching CRC-32. The
fixture header is cleared before leaving the SPL, so nothing is saved to
flash. Linux was not started because the USB/FDL chain loads no OpenSBI;
that is outside the DDR firmware.

## Request R2 — Register-level specification of the training stages

The free quickboot path works with a reference envelope. The next goal is
a result produced by our own training. docsClean/07 says
`SequenceCtrl = 0x0009` (DevInit + RdDQS) alone gives `0x4e`/`0x4f` within
1–2 taps of a full run, so the stages are asked in this order: RdDQS first,
then WrLvl, RxEn, WrDq, MxRdLat, DRAM DCA, LPCA. Our sweep and
eye-selection code (docsClean/07 three-level model) is ready; what is
missing is how each stage drives the hardware.

### U1 — The transfer-and-compare primitive
How does the PMU "transfer the selected training pattern and compare the
returned data" for one candidate point? At the level of the DevInit
description: which CSRs configure the pattern (PHY pattern generator, or
the LPDDR5 `RDC` read-DQ-calibration command with the MR31/MR32 pattern
through the ACSM), the ACSM entries of a read burst (and of a write burst
for the write stages: halfword encoding, as given for MRW/MPC), which CSRs
start it and report completion, and which CSRs hold the per-lane / per-bit
compare result or error count (index, width, how they are cleared). Is the
comparison done by PHY hardware or by PMU code reading captured data?

### U2 — RdDQS (`SequenceCtrl[3]`) sequence
The register sequence of RdDQS: setup writes before the scan, the scanned
CSRs (`0x01rl4e`/`0x01rl4f`: which is which, and the role of
`0x01rl50`/`51`), scan range, step and order (per rank, per lane, per
bit?), the RX VREF CSR and its scanned range (2D), the settle delay after
each candidate, how the passing window and the final value are chosen
(centre, rounding), every CSR and message field written at the end
(`RxClkDly_Margin`, `VrefDac_Margin`, others), and the restore writes on
exit. Reference values of the first candidates and of the final write for
one lane would let us check our implementation step by step.

### U3 — WrLvl (`[1]`) and RxEn (`[2]`) sequences
The same for write leveling (`0x01r00c`/`0x01r00d`, the LPDDR5 WCK2CK
leveling mode in MR18, which DQ feedback is sampled and where it is read)
and receive enable (`0x01rl26` and related coarse/fine CSRs).

### U4 — State after `SequenceCtrl = 0x0009`
docsClean/07 says `0x0009` works because "the pre-training tables already
hold nominal leveling values". In experiment 013 the reset value of
`0x01r00c`/`0x01r00d` was `0x0000` (the pre-training table does not write
them) and rank 1 was one beat off until `0x01r00d` was restored to
`0x97`–`0x9c`. After a `0x0009` run, what do `0x01r00c`/`0x01r00d`,
`0x01rl26`, `0x01rl10..13` and `0x01rl24..27` hold, and does the memory
test pass on both ranks? Which stages are the minimum for a working
16 GiB at 6400 MT/s?

### U5 — Order and repetition inside a full run
For `SequenceCtrl = 0x125f`: the actual execution order of the stages
(major messages in order with their meaning), which stages run more than
once (retraining loops, the 18 sub-sweeps per lane of the 2D contour), and
which CSRs a later stage changes that an earlier stage wrote.

### Experiment 015 data (host read-eye scan; answers part of U2, data for S2)
On working DRAM (experiment 013 path, envelope E1) the host stepped each
`0x01<r><l>4e` / `4f` over 0..126 with a read-only compare at each value:
- `r` is the data byte and `l` the bit (CSR `0x01<r><l>4e/4f` moves data
  bit `8r + l`); lane 8 has no effect on data;
- both `4e` and `4f` affect all addresses (both ranks), and a bit of
  either PHY fails in every 256 MiB block;
- windows are 82–122 taps wide (median ~100), trained values within a few
  taps of the centre, margin ≥ 24 taps; `4e` windows sit ~10 taps higher
  than `4f`;
- host writes take effect at once, without a commit strobe.

The quickboot path itself failed the memory test in 2 of 3 boots of this
experiment (whole byte lanes, identical firmware and logged values): 5
clean boots of 7 overall. `0x200cf` reads `0x1f` at every point of our
quickboot path (before DQ reset, after the PLL sequence, after step 6 and
for 120 ms after), on both PHYs.

## Follow-up questions after experiment 015

### V1 — `0x200cf` stuck at `0x1f`
In the reference quickboot, what does `0x200cf` read before step 6, right
after `0x2f0c3 = 1`, and at completion (and `0x2004e` after Pass 3)? If it
moves there and not here, which earlier write enables it: is there a
calibration clock/enable (for example bits of `0x200c6`, `0x200e1`,
`0x200e2`, `0x20310`, `0x2f310`, `0x2f0f8`, or the host `0xc0080` setting)
that our path leaves off? Is `0x200cf` readable through the PMU at all in
this state, and is `0x1f` a "not locked" code?

### V2 — What `4e` and `4f` are
Both `0x01<r><l>4e` and `4f` move bit `8r + l` at every address, so they are
not a per-rank pair. Are they the two capture phases (even/odd, or the
true/complement read strobe), and what are `0x50`/`0x51` (both `0x35` in
the envelope)? Why would a few bits show no error at any `4e` or `4f`
value (`0x01014f`, `0x01024f`, `0x01034f` on PHY0, `0x01034e` on PHY1)
while their neighbours have ~100-tap windows?

### V3 — Per-boot byte-lane alignment
The remaining failures are whole byte lanes (bits 16–23 or 16–31 reading
`0xff`, `0x00` or shifted data) in 2 of 7 boots, with per-bit read delays
that have ≥ 24 taps of margin. Besides the DLL recalibration, what in the
reference quickboot sets the per-byte coarse read timing on each boot
(the extra MR6/MR7/MR40 writes of S1, a per-byte FIFO/pointer reset, the
`0x02f052` pulses, of which the flow issues six and we issue one)? Where
do the other five `0x02f052` pulses occur?

## Status after docsClean `3cff3d8` (2026-11-16)

| Question | Status |
|---|---|
| S1 MR6/MR7/MR40 | **Answered, corrected**: the quickboot-specific writes are per-rank `MR40 = 0x40` and `MR37 = 0x40` (ACSM `cmd 6`, wait `0x22`), after an `MR16`/`MR28` setup, the table burst and ZQCAL, then `MR28 = MR28_A0 \| 2`, `cmd 0x28`, NOP. Implemented except the `MR16` setup and `cmd 0x28` (W5) |
| S2 / V1 `0x200cf` | **Answered**: it is live only while `0x2f0e0 = 1`; sample it before `0x2f0c3 = 1`. Implemented: `0x2004e = 0x0c`/`0x0d`, the reference values (experiment 016) |
| S3 / T1 `0x01r00d` | **Confirmed**: `0x0d` is in Pass 1 (rank-1 write leveling); `0x19/1b/22/23` are Pass 3 |
| V3 `0x2f052` pulses | **Answered**: five sites (before the canary, after Pass 1, after Pass 2, after Step 5 before MRW, after Pass 3). Implemented (firmware and host) |
| U1 transfer-and-compare | **Answered in outline**: compare done by PHY hardware; burst at ACSM entry 200; per point: VREF `0x01<d>fb5`, delay in lane broadcast, one-shot, result `0x01<d><l>b7`, clear `0x01f0bb`. Pattern generator and pattern MR values not given (W1) |
| U2 RdDQS | **Partly answered**: 1D pass (`Pattern` 4 or 7), then two 2D passes (`Pattern 0`) around an `MR46 = 1 → 0` toggle, centroid and margins, results in `0x01<r><l>4e/4f` and `0x00<r><l>12`; `50/51` stay seeds. Scan range, step, order and the exact writes are not given (W2) |
| U3 WrLvl / RxEn | **Partly answered**: swept CSRs (`0x01<d>f<0x2a+rank>`; `0x01<d><l>aa` committed to `0x01<d><l><0x24+rank>`), setup CSRs; values of the 19-entry init sequence and the scan details not given |
| U4 `0x0009` | Not answered |
| U5 order | **Answered**: bit-aligned passes with retraining loops (`DisableTrainingLoop`), 2D refinement after the 1D stages, MxRdLat last |
| V2 `4e`/`4f`/`50`/`51` | **Partly answered**: `50/51` are pre-training seeds never selected on LPDDR5; what distinguishes `4e` from `4f` is not stated |

### Experiment 016 data
Quickboot with the 8110257 fixes: the DLL code is now sampled
(`0x0c`/`0x0d`), ZQCAL and the MR40/MR37/MR28 bursts complete; a boot with
no other change still failed the memory test with byte lane 1 reading
another burst.

A second start of our firmware in the restored state (after Pass 3 and the
ACSM image) ran an RdDQS probe: `0x20079 = 0x40`, `0x01f0b3 = 1`,
`0x01f0b4 = 1`, `0x01f0b1 = 1`, `0x01f0b0 = 0x34`, `0x2002a = 1`,
`0x20041 = 1`, `0x2f0a0` pulse, then per point the delay in lane-broadcast
form, `0x20022 = 200`, `0x20023 = 219`, one-shot, read `0x01<d><l>b7`,
`0x01f0bb = 0x3ff → 0`. The burst reaches done (4 polls; 48 with
`0x20042 = 0x108`, `0x20044 = 2`). `0x01<d><l>b7` is `0x0000` for every
lane at every `4e`/`4f` value from 0 to 126, and `0x0100b0..bf` are
identical at the trained delay, 0 and 126, also with `0x01f<l>be = 0x41`,
`0x70061..64 = 0xffff`, `0x2007a = 3`, `0x2007e = 0xf` and `0x000a4 = 0`.
The memory test is clean after the probe (2 of 3 boots).

The host cannot rewrite the message block after a PMU run: with
`0xd0099 = 1` DMEM reads but a write does not land; with `0xd0099 = 9` it
reads `0`.

## Follow-up questions after experiment 016

### W1 — What arms the hardware compare
With the burst configuration of docsClean/07 the entry-200 burst runs but
`0x01<d><l>b7` never reports an error. Please give, for one RdDQS 2D
candidate point on the reference, the complete register state that
differs from the final (envelope) state: `0x70011`, `0x70060..65`,
`0x07<lane>024..2b`, `0x07<lane>062`, `0x7f011`, `0x7f0d6/d7`, `0x7f060`,
`0x01<d><l>b0..bf` (which of these enables the comparator, and the
"resting/default per-lane comparison state `0x41`": which CSR), `0x20079`,
`0x2007a/7e`, `0x20042/44`, `0x000a4`, and any DFI/ownership register the
burst needs. In which order are they written before the first one-shot?

### W2 — The result word
What do the 16 bits of `0x01<d><l>b7` mean (per-UI error flags, a count, a
pass flag), which value is PASS, and does `0x01f0bb = 0x3ff → 0` have to
be issued before the burst as well? Does the burst at entries 200..219
write to the DRAM first (write-FIFO then read-FIFO) or only read, and
which rank does it address (is the rank selected by a CSR or compiled into
the burst)?

### W3 — `MR46` and the pattern mode registers
"Toggling `MR46 = 1 → 0` via `0x01f001`": is `0x01f001` a PHY CSR that
makes the PHY send the MRW, or a shadow? Which `MR20/31/32/33/34` values
does `Pattern 0` use, and are they sent before the sweep?

### W4 — RdDQS scan details
For the 1D pass and each 2D pass: scanned CSR (lane broadcast of `4e`,
`4f`, or another), range and step, the VREF rows actually visited (64 rows
from a 4-bit field?), order of loops, and the final writes per lane (how
`X_c` maps to `4e` and to `4f`, which our host scan shows ~10 taps apart).

### W5 — `MR16` setup and `cmd 0x28` in quickboot step 5
The ACSM halfwords of the initial "`MR16 |= 0x45` setup" (is `MR16` written
with `MR16_A0 | 0x45` before the table burst and `MR16_A0 & 0xbc` in it?),
of `cmd 0x28` (`CA_rising = 0x40`, `cs_mask = 3`, `delay = 2`) and of
`cmd 7` with `delay = 0x1e`; and the place of the clock-enable step
(`0x200a2 |= 1`, `0x200f8 = 1`) and of the switch back to the PLL
(`0x200f8 = 0`, `0x200a2 |= 2`) relative to the MRW bursts and step 6.

### W6 — Message block after a PMU run
How does a host change the message block (for example `SequenceCtrl`)
between two PMU runs without reloading DMEM from scratch? After a run,
writes with `0xd0099 = 1` do not land and DMEM reads `0` with
`0xd0099 = 9`. What does the reference do when it runs training twice
(1D then 2D messages, or a retry)?

## Status after docsClean `eae6813` (2026-11-16)

| Question | Status |
|---|---|
| W1 arming | **Answered** (pattern generator values, `0x2006e`, `0x01f056`, `0x01f0a7`, `0x200c0/c1`, pattern MRs, `0x01f001` + `MR46 = 4`, exit sequence). Implemented; **not sufficient on the board** (experiment 017) |
| W2 result word | **Answered**: boolean, `0` = PASS; sticky clear between bursts; the entry-200 burst is a per-rank write-then-read |
| W3 `MR46`, pattern MRs | **Answered**: `MR33 = 0x3c`, `MR34 = 0x5a`, `MR31 = MR32 = 0`; `0x01f001 = 1` before `MR46 = 4`, cleared after `MR46 = 0` |
| W4 scan | **Partly answered**: outer `4e`/`4f` per lane (0..127), inner `0x01<d>f10/12` (rank 0) or `11/13` (rank 1), 0..127; 1D midpoints averaged with `50/51`. The trained `0x10..13` are `0x13b`–`0x14d`, outside 0..127 (X3) |
| W5 quickboot step 5 | **Answered**: `MR16 \|= 0x41` on Pass 0, `\|= 0x45` + NOP, `&= 0xbc` on Pass 1; `cmd 0x28` slot `c028 0000 0000 0010`; clock-enable step after the MR tail; PLL switch before the bursts. Not implemented yet |
| W6 DMEM re-access | **Answered**: `0xd0099 = 1`, `0xd0000 = 0`, **`0xc0080 = 7`**, write, `0xd0000 = 1`, `9, 1, 0`. We used `0xc0080 = 3`; not retried (the firmware-side switch works) |

### Experiment 017 data
With the eae6813 arming in our RdDQS probe (second PMU start after the
host-assisted quickboot restore), every ACSM one-shot completes and
`0x01<d><l>b7` is `0x0000` in every frame: `4e`/`4f` over 0..124 on both
ranks, and the write delays `0x11`/`0x13` (rank 1) and `0x10`/`0x12`
(rank 0, burst chip select patched from `hw0[15:14] = 2` to `1`) over
0..504. `0x0100b0..bf` after a burst reads `0034 0001 0000 0001 0001 0001
0000 0000 0000 0001 0001 0000 0000 0000 0001 0000` in all cases. Adding
`0x000a4 = 1`, `0x200f8 = 1` (already 1) or the reference clock changes
nothing.

## Follow-up questions after experiment 017

### X1 — What else the data path needs
Our probe starts from the quickboot-restored final state, not from DevInit
plus the earlier stages. Which registers does full training have set at
the first RdDQS candidate that the final (envelope) state does not: for
example DFI/PHY ownership or data-path enables in group `0x02`
(`0x20031`, `0x2002a`, `0x20041`, `0x3f084`, `0x1f00a`, `0x000a4`,
`0x2001a`), the dbyte TX/RX enables, the per-lane `0x01<d><l>be` and
`0x01<d><l>b9/ba` (which read `1` on lane 0), `0x01f007`, `0x01f009`? A
diff of all group `0x00`–`0x07` CSRs between "just before the first RdDQS
one-shot" and the final state would settle it.

### X2 — Does the burst reach the DRAM
In the reference, how many `0x20021` polls does one entry-200 one-shot
take, and is there any CSR that shows the read data or a read-valid
count after it (so we can tell "burst did not drive DQ" from "comparator
off")? Do the ACSM read/write entries (`0x001c`/`0x0060`, `0x002c`/`0x0020`)
need `0x20041 = 1` or another routing value than the MRW bursts?

### X3 — The inner scan register and its range
The trained `0x01<d><l>10..13` are `0x13b`–`0x14d`. If the RdDQS inner
scan writes `0x01<d>f10..13` with values 0..127, how do these reach
`0x13b`, or is the inner scan index mapped to a register value (base +
index)? A list of the first writes of one RdDQS candidate sweep (CSR,
value), in order, up to the first `b7` read, would let us reproduce it
exactly.

### Experiment 018 data (W5 implemented)
Quickboot with pass 0 (`MR16 | 0x41`), `MR16 | 0x45` + NOP, pass 1
(`(MR16 | 0x45) & 0xbc`), ZQCAL, per-rank MR40/MR37, MR28, the `cmd 0x28`
slot and the NOP: 2 of 3 boots clean. The failing boot is nearly clean in
the lower 8 GiB (rank 0) and reads data shifted by 8 bytes in a quarter to
a half of the words of the upper 8 GiB (rank 1). The MR sequence is not
the cause of the per-boot failures.

### Y1 — What still differs from the reference quickboot
Known differences of our flow: (a) Pass 1/2 are written by the host over
MMIO before the PMU starts, not by the PMU after phase 0 (so before the
canary, the `0x2f052` pulse and the `0x20090` write, and with the PMU
clocks in the host's pre-start state); (b) the clock-enable step after the
MR tail is not done; (c) our DRAM reset / PLL sequence is DevInit Step 3.5
followed by the Step 6.1 flush. In the reference, in which clock state
(`0x200a2`, `0x200f8`, `0x20078`) do step 6 and Pass 3 run, and what are
`0x200a2`/`0x200f8` at completion? Is there a step between DRAM reset and
the MRW bursts that aligns the PHY to the DRAM per boot (a WCK2CK
synchronisation or a CAS command, `0x0200e2`, a per-dbyte reset) that the
step list does not show? A CSR write trace of one reference quickboot run
(index, value, in order) from the DQ block reset to completion would let
us compare line by line.

## Status after docsClean `e00a07a` (2026-11-17)

| Question | Status |
|---|---|
| Y1 quickboot differences | **Answered and confirmed on the board**: the reference switches back to the direct clock after the MR tail, clears `0x2006e`, runs a per-rank step, refreshes `0x20072/73` and `0x90808/13`, clears `0x01f0b3/b4`, and only then runs step 6. Implemented: memory test clean in **10 of 10** boots (experiment 019), against about 2 of 3 before |
| X1 preconditions | **Answered**: PLL clock mode, `0x200c0/c1 = 0` on K3 (not 8), `0x20072/73`, `0x2007a/7e = 0`, per-pass `0x7f011`/`0x7f060`, `0x0100be = 1`, `0x01<d><l>80 = 0`, `0x20090 = 1`; "no hidden arming state gates `b7`". Implemented; `b7` still 0 (experiment 019) |
| X2 burst reaching the DRAM | Not answered |
| X3 inner scan range | Not answered |

### Experiment 019 data
RdDQS probe after the new quickboot, three boots: PLL clock mode entered
from direct clock (`0x200f8 = 0`, then `0x200a2 = ..10`), `0x20072/73 = 3`,
`0x2007a = 0x2007e = 0`, `0x2f0a0` pulse, `0x2006e = 0`, `0x01f056 = 1`,
`0x01f0a7 = 0`, `0x200c0 = 0x200c1 = 0`, `0x20079 = 0x40`, `0x01f0b3 =
0x01f0b4 = 0x01f0b1 = 1`, `0x01f0b0 = 0x34`, `0x7f061..64 = 0xffff`,
`0x7f065 = 0`, `0x7f011 = 0x16`, `0x7f060 = 0x88`, `0x7f0d6/d7 = 0x100`,
`0x3f084 = 0`, `0x01f00a = 0`, `0x2002a = 1`, `0x20041 = 1`; MRW one-shots
from entry 0 (MR33 = `0x3c`, MR34 = `0x5a`, MR31 = MR32 = 0, cs 3), then
`0x01f001 = 1`, MRW MR46 = 4; the 20-entry burst written by the firmware
at entry 200 (cs field 2, then 1); per point `0x20022 = 200`,
`0x20023 = 219`, `0x20027 = 0`, `0x20020 = 1`, poll `0x20021` (done after
4 reads), `0x20020 = 0`, read `0x01<d><l>b7`, `0x01f0bb = 0x3ff → 0`.
Result: `b7 = 0` for every lane at every `4e`/`4f` (0..124) and every
`0x10`–`0x13` (0..504). After the probe (exit sequence, saved values
written back, clock mode as found) the memory test fails with ~30 % of the
words wrong, mostly unstable on re-read; the same quickboot without the
probe is clean 10 times.

## Follow-up questions after experiment 019

### Z1 — A write trace of one RdDQS candidate
We cannot find what is missing by inspection. Please publish, from a
reference full-training run, the ordered list of CSR writes and reads
(index, value) of **one** 2D RdDQS candidate sweep on one dbyte and rank:
from the last write before the burst is built to the first few `b7` reads
(expected: non-zero at a failing point), including the ACSM SRAM writes
and every `0x20020`–`0x20027` access. With the number of `0x20021` polls
per one-shot.

### Z2 — What a failing point looks like
At a candidate that fails in the reference, what is the value of
`0x01<d><l>b7`, and do other registers change (`0x01<d><l>b8`–`bf`,
`0x07<lane>0xx` status)? Is `b7` cleared by `0x01f0bb` or by the next
burst? Is the comparison between written and read-back data (so both the
write and the read must reach the DRAM), or against the PHY pattern
generator only?

### Z3 — Leaving the PHY as found
After our probe the memory test fails, although every register we changed
is written back and the clock mode is restored. Which of these cannot be
undone by rewriting the old value: the direct ↔ PLL clock switches after
step 6 (does the DLL code of `0x2004e` have to be re-sampled?), the
`0x3f084`/`0x01f00a` routing change, `MR46`/MR31–MR34, or the write bursts
to the DRAM? What does the reference do at the end of training to enter
mission mode (the writes that set `0x030084 = 1`, `0x01000a = 1`)?

## Open questions as of 2026-11-17 (summary)

Everything above is the chronological record. Still open, in priority
order for an independent training:

| Id | Topic | Blocks |
|---|---|---|
| Z1 | Ordered CSR / ACSM write trace of one reference RdDQS candidate up to the first non-zero `0x01<d><l>b7` | RdDQS: the compare never reports an error from our firmware |
| Z2 | Value of `b7` at a failing point; what the compare compares (written vs read data, or pattern generator) | RdDQS |
| X2 | Whether the entry-200 burst reaches the DRAM; poll count per one-shot in the reference | RdDQS |
| Z3 | Which state change of the probe cannot be undone by rewriting old values (clock switches after step 6, ACSM routing, MR46/MR31–34, writes to DRAM); how the reference enters mission mode | running a stage after quickboot |
| X3 | Inner scan register range: trained `0x10`–`0x13` are `0x13b`–`0x14d`, the documented scan is 0..127 | RdDQS / WrDq |
| U3 | Values of the WrLvl 19-entry init sequence; RxEn scan details | WrLvl, RxEn |
| U4 | State after `SequenceCtrl = 0x0009` (minimum stages for working DRAM) | stage plan |
| V2 | What distinguishes `4e` from `4f`; why four bits show no read-delay effect | interpretation |
| W6 | Untested: DMEM write between runs with `0xc0080 = 7` | convenience (worked around) |

Closed and confirmed on the board in this period: the quickboot order
(Y1: 10 of 10 boots), the DLL sampling (S2/V1), the `0x2f052` pulses (V3),
the MR sequence (S1/W5), `0x01r00d` in Pass 1 (T1), the pass partition
(Q1/R1).

## Status after docsClean `31018e9` (2026-12-06)

| Question | Status |
|---|---|
| V2 `4e`/`4f`/`50`/`51` | **Answered**: `0x01<d><l>4e` controls the even DQS beat (`bits 0..31` of CPU 64-bit word), `0x01<d><l>4f` controls the odd DQS beat (`bits 32..63`), `l = 8` is DBI/DMI, physical `addr & 0x100` alternates `DDR0`/`DDR1`. |
| X3 inner scan range | **Answered**: `0x01<d><l>10..13` stores packed RX VREF `(coarse << 7) | fine` from `vref_seed + Y_opt` (`0x009f + 0x1a` → `0x0139`), explaining `0x0105..0x013a`. |
| Z3 mission mode | **Clarified**: normal training enters mission mode via the host post-training table `phyinit_lp5_training()`; the probe after quickboot broke mission mode by switching clocks and modifying MRs/FIFOs after Step 6 without DLL recalibration (`0x2004e`). |
| `BitTimeControl` / 2D eye / ACSM | **Answered**: `CSR[0x020027] = 0x000f` (16 bursts) when `MsgMisc[2] == 0` and `B == 0`, narrow-row rejection `right - left < 5` → `(127, 0)`, `Train2DMisc[10]` optimizer selection, and full `hw[0..7]` → `S0..S7` ACSM packing (`appendix-acsm-encoding.md`). |

## New after experiment 022 (2026-12-06)

### AA1 — DRAM never answers during our cold training
After our cold DevInit (`SequenceCtrl = 0x125f`), WrLvl sees no DQ
transition on any delay, RxEn sees no DQS window on any delay, and the
RdDQS compare flags all 9 lanes in `0x01<d>0bc` for both an all-0 and an
all-1 expected pattern (`MR33/MR34` set to match), with `b7` always `0`.
1. What, after DevInit and before WrLvl, must be true for the DRAM to answer
   (FSP / `MR16` state, `MR1`/`MR2` read and write latency written in
   DevInit, `MR18` WCK, CBT/LPCA result, ODT `MR11`/`MR17`)? Which of these
   does the reference DevInit write, in order, with values for 6400 MT/s?
2. Which PHY CSRs enable the receive path for training reads (receiver
   enable, `0x01<d>0b9`/`0ba`, DQS gate mode, `0x01<r><l>80`), and their
   values in the reference at the first RxEn candidate?
3. A cheap check that the DRAM answers at all (since no MRR is used): which
   register shows DQS activity or a received word after one `RFF`?

## Status after docsClean `2cff13d` (2026-12-06)

| Question | Status |
|---|---|
| AA1.1 DRAM state before WrLvl | **Partly answered**: `LPCA` must run before `WrLvl`/`RxEn` so CA/WCK/FSP are valid; no per-MR list or values for 6400 MT/s |
| AA1.2 receive-path enables | **Answered**: `0x01<d>fb5 = (vref << 10) \| 0x0001` arms `b7` (bit 14 **not** set on K3; we wrote `0x4001`); 5-write initial clear `0x01f0bb = 0 → 0x1ff → 0x3ff → 0x1ff → 0`; `0x01f0b9/ba = 0` for `RdDQS`/`RxEn`, `1` for `WrLvl`/`MxRdLat`; `0x01<d>0bc` is never used by the PMU |
| AA1.3 cheap "DRAM answers" check | **Not answered** |
| U3 WrLvl 19-entry init | **Answered**: full ordered list (`0x01ffb5/0x01f0b5/0x01f4b5`, `b3/b4/b9/ba/b1`, `0x07f060/65`, `0x07ff28..2b`, `be` lanes 0 and 4, `0x01ffaa`, `0x01f0a7 = 0x300`), pre-table (`0x01f097 = 0`, `0x01f093 = 0x200`, `0x02003f`), sweep loop (`0x020044`, `0x02003d/3e`, `0x020042 \|= 0x80`, `0x020079` pulse, packed coarse/fine, ≤ 11 steps, ACSM one-shot per step) and epilogue |
| U3 RxEn scan details | **Answered**: `b3 = b4 = 0x1ff`, `b0 = 0x0100b0 \| 0x30`, `b2 = 1`, `be = 1 << lane`, fine loop then 32-pass coarse loop (`+0x400` while `b7 ≠ 0`), repack `(v & 0x3ff) \| ((v >> 4) & 0xfc0)`, `− 0x80`, clear `0x01f0a7`/`0x01f0b1` |
| U4 minimum stages | **Answered**: `0x0009` is not enough from cold; full chain `DevInit → LPCA → WrLvl → RxEn → RdDQS → WrDq → MxRdLat` |
| Z1 ordered RdDQS candidate | **Answered** (ordered list in docsClean/07 "exact ordered sequence for one RdDQS candidate") |
| Z2 what is compared | **Partly answered**: `Pattern = 0` writes the pattern into the DRAM write FIFO and reads it back (no `MR31`–`MR34` writes); `MR31`–`MR34` only for `RDC` patterns. Value of `b7` at a failing point not given |
| MR46 / `0x01f001` | **Corrected**: `0x01f001 = 0` and `MR46 = 0` for the main 8-lane `RdDQS` sweep; `1` / `0x04` only for the separate DBI/lane-8 pass |
| X2 burst reaches DRAM / poll counts | **Not answered** (implied yes; no counts) |
| W6 `0xc0080 = 7` | Ours to test |

New open details:

- AB1: contents of the "3-command ACSM sync burst" in the WrLvl pre-table and the unit of `delay(5000)`.
- AB2: the WrLvl sweep enables lanes 0 and 4 only (`be`, `b5`) and reads `0x01<d>0b7`. Is lane 4 read anywhere, or is it only there to drive the strobe?
- AB3: the `MR46 = 0x04` DBI/lane-8 pass of `RdDQS`: which inner/outer registers does it sweep, and is it 1D only?

### AB4 — `b7` still constant with the 2cff13d contract (experiment 023)
After the host-assisted quickboot (DRAM verified working), our firmware runs
the RdDQS candidate sequence exactly as listed in docsClean/07 @ `2cff13d`
(PLL clock, `0x0100be = 1`, `0x01<d><l>80 = 0`, `b9 = ba = 0`,
`0x020090 = 1`, pattern generator `0x07f061..64`, `0x07<l>024..2b = 0x5a3c`,
`0x07f065 = 0`, `0x07f0d6/d7 = 0x100`, `0x07f011 = 0x16`, `0x07f060 = 0x88`,
routing `0x3f084 = 0`, `0x01f00a = 0`, `0x02002a = 1`, `0x020041 = 1`,
`0x020072/73`, `0x02f0a0` pulse, `0x0200c0/c1 = 0`, `0x020042/44 = 0`,
`0x01<d>fb5 = 0x2001`, 5-write `0x01f0bb` clear, entry-200 burst,
`0x020027 = 0xf`). Sweeping `0x01<d>f4e` over 0..126 gives `b7 = 0` on every
lane at every tap, although 0 and 126 are outside the read window measured
by CPU reads.
1. Is anything in group `0x01` (`0x01f0b2`, `0x01f0b3/b4` value, `0x01f056`,
   `0x01f0a7`) or group `0x07` required for RdDQS that is not in the list?
2. Does the compare need a **write** to reach the DRAM first in the same
   P-state (`0x01<d><l>26..29` write delays, `0x01<d>0(0x28+r)`)?
3. A register in the reference that changes at a failing candidate other than
   `b7` (sticky status, error counter), to confirm the burst ran a compare.
