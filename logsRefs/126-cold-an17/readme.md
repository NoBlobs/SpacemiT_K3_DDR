<!-- SPDX-License-Identifier: CC-BY-SA-4.0 -->
# 126 — Cold FSP switching through AN17

Cold FDL, FT232, PMU0. Firmware r185 from 909df8e, SequenceCtrl 0x100f.
Both low-speed FSP launches completed with 12 slots and no SRAM mismatch
(tags 486 and 488). DevInit, LPCA, WrLvl and RxEn returned TRAIN_OK.
All eight RxEn results locked at pass 15. R0 gates were 0453/0479/0471/044f
and R1 gates were 0459/0479/0471/0451.

The first Pattern 4 rising-edge scan on R0 returned no passing window
on any of the 32 main lanes. All four Vref rows had minimum mismatch
counts 510/512/510/510 and zero invalid samples (tag 420). The stage
stopped before the falling edge and R1. Mailbox ff preceded SPL -110.
The final serial capture timeout followed the board's reset request.

AN17 did not open the eye in this configuration. The run predates the AN20
implementation and does not enable bits 7, 8 or 10.
