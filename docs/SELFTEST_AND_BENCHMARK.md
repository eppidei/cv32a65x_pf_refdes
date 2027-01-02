# CPU Self-Test, Fabric IRQ Suite & Cross-Core Benchmark

[Back to Main ReadMe](../ReadMe.md)

---

## 1. Summary of In-Memory Verification Reports

When `cv32a65x-cpu-selftest` boots on hardware, `main()` runs all three verification stages back-to-back in `< 600 ms` and publishes structured reports in LSRAM (as DWARF globals and fixed-address mailboxes) for inspection via SoftConsole Expressions or GDB:

| Global Symbol | LSRAM Mailbox | Magic PASS Value | Expected Mask / Status | Purpose |
| :--- | :---: | :---: | :---: | :--- |
| **`g_selftest_report`** | `0x8000_FF00` | `0xC0FFEE00` | `overall_passed == 1`, `passed_mask == 0x7FFF` | 15-suite `RV32IMCB` + `Zcb` + `CV-X-IF` + dual-issue scoreboard + 8-entry PMP + BHT + CLINT + `WFI` self-test |
| **`g_fabric_test_report`** | — | `0xFAB10000` | `overall_passed == 1`, `passed_mask == 0x3` | Step-by-step AXI4-to-APB3, Dual-Port `RAM1K20` LSRAM & 17-channel `MEIP` IRQ verification |
| **`g_benchmark_report`** | `0x8000_FE00` | `0xBE4C0000` | `benchmark_passed == 1`, `combined_checksum == 0x64D4D6B9` | 6-kernel CPU/DSP/AXI4/IRQ benchmark + `Zihpm` branch-predictor & stall telemetry |

> **Tip:** While halted in the idle loop (`g_heartbeat_counter` incrementing), set `g_rerun_apb_suite_req = 1`, `g_rerun_fab_irq_suite_req = 1`, or `g_rerun_benchmark_req = 1` in SoftConsole's **Expressions** view and click **Resume** to re-run any suite live without resetting the target.

---

## 2. 15-Suite CPU Architectural Self-Test (`g_selftest_report`)

| Mask Bit | Suite | Verified CVA6 (`cv32a65x`) Hardware & ISA Features |
| :---: | :--- | :--- |
| `0x0001` | **0. CSRs, Identity & `Zihpm`** | `misa == 0x40001106` (`RV32IMCB`), `mvendorid == 0x0602`, `marchid == 0x03`, `mhartid == 0`, all 6 CSR ops on `mscratch`, `mcountinhibit`, and `mhpmcounter3..8` load/store/branch/mispredict/stall event counting |
| `0x0002` | **1. Dual-ALU RV32I & Shifts** | `ADD`/`SUB` wraparound, signed/unsigned `SLT*` boundary edges, `LUI`/`AUIPC`, and all `0..31` shift amounts for `SLL`/`SRL`/`SRA` across dual integer ALUs (`NrALUs = 2`) |
| `0x0004` | **2. Control Flow & BHT/RAS** | Forward/backward taken & not-taken `BEQ`, `BNE`, `BLT`, `BGE`, `BLTU`, `BGEU`, `JALR` LSB clearing, and recursive call/return exercising the 32-entry BHT and 2-entry RAS across 64-bit fetch packets |
| `0x0008` | **3. Dual-Issue Scoreboard & Hazards** | 8-entry speculative dual-issue scoreboard (`NrScoreboardEntries = 8`) RAW/WAW forwarding, `LW->ADD` / `LW->MUL` load-use stalls (`CVA6_HPM_PIPELINE_STALL`), `LW->JALR`, `MUL->ALU`, `DIV->ALU`, and `CSRW->CSRR` serialization |
| `0x0010` | **4. AXI4 LSU & 2-Entry Store Buffer** | All 4 `WSTRB` byte/halfword lanes, store-buffer-to-load forwarding (`NrStoreInFlight = 2`), `NrLoadPipeRegs/NrStorePipeRegs = 1` pipeline staging, and store-priority data-plane ordering |
| `0x0020` | **5. `Zifencei` Dynamic Code** | Emits machine code into LSRAM via `M_AXI_DATA`, executes `fence.i`, calls via 64-bit burst `M_AXI_INSTR`, patches in-place, and re-verifies dual-issue frontend synchronization |
| `0x0040` | **6. `RV32C` + `Zcb` (`11` ops)** | All compressed quadrants, `+2`/`+6`-aligned 64-bit packet-straddling 32-bit fetches, plus all `11` `Zcb` ops (`c.lbu`, `c.lhu`, `c.lh`, `c.sb`, `c.sh`, `c.zext.b`, `c.sext.b`, `c.zext.h`, `c.sext.h`, `c.not`, `c.mul`) |
| `0x0080` | **7. `RV32M` Multiplier (`2,048` ops)** | Sign/carry corners + `256` Xorshift32 pairs across `MUL`/`MULH`/`MULHSU`/`MULHU` (`MACC_PA` DSP datapath) vs. bit-serial RV32I reference |
| `0x0100` | **8. `RV32M` Serial Divider (`2,048` ops)** | `div-by-0`, `INT32_MIN / -1`, all 32 shift distances (`0..31`), and random pairs across `DIV`/`DIVU`/`REM`/`REMU` + `q*d + r == n` identity |
| `0x0200` | **9. `RV32B` Bit-Manip (`32` ops)** | All `32` `Zba` (`sh1add`, `sh2add`, `sh3add`), `Zbb` (`andn`, `orn`, `xnor`, `clz`, `ctz`, `cpop`, `max/u`, `min/u`, `sext.b/h`, `zext.h`, `rol`, `ror`, `rori`, `orc.b`, `rev8`), `Zbc` (`clmul`, `clmulh`, `clmulr`), and `Zbs` (`bclr/i`, `bext/i`, `binv/i`, `bset/i`) instructions (`407` vector checks vs. pure C reference) |
| `0x0400` | **10. `CV-X-IF` Coprocessor Probe** | Runtime trap-guarded probe of `custom-3` (`0x7B`): verifies clean `ILLEGAL_INSTR` rejection when `CVXIF_COPRO_EN = 0` (`*_OPTIMIZED`), or full `MADD`/`MSUB`/`NMADD`/`NMSUB`/`PERM_ACC`/`LONG_ADD` execution when `CVXIF_COPRO_EN = 1` (`*_ORIG`) |
| `0x0800` | **11. Exceptions & Precise `mtval`** | `ECALL` (`mcause=11`), 16-bit `c.illegal`, 32-bit illegal opcode, unimplemented `time` CSR (`0xC01`, `mcause=2`), and precise misaligned `LH`/`LW`/`SH`/`SW` traps (`mcause=4/6`) verifying exact faulting addresses in `mtval` |
| `0x1000` | **12. IRQ Priority & 256B `mtvec`** | Simultaneous `MEIP` + `MSIP` + `MTIP` arbitration verifying standard RISC-V precedence **`MEIP` (`11`) > `MSIP` (`3`) > `MTIP` (`7`)** (`irq_priority_order == 0x0B37`) + runtime switch between Direct (`MODE=0`) & 256B-Vectored (`MODE=1`) `mtvec` |
| `0x2000` | **13. CLINT Prescaler & `WFI`** | Dynamic `MTIME_PRESCALER` scaling (`4` vs `32`, restored to `72`/`45`), 64-bit `MTIME`/`MTIMECMP` interrupts, and two `WFI` sleep-to-ISR wakeups |
| `0x4000` | **14. 8-Entry RISC-V PMP (`NrPMPEntries = 8`)** | Full R/W of `pmpaddr0..7` & `pmpcfg0..1`, `G = 1` (8-byte) bit-0 masking, `0`-hardwiring of unimplemented entry 8 (`pmpaddr8`, `pmpcfg2`), WARL rejection (`R=0,W=1` and `NA4`), `TOR` lock (`L=1`) immutability on `pmp7` + predecessor `pmp6`, permitted M-mode read (`R=1`), trapped M-mode store (`mcause=7` + exact `mtval`), and trapped M-mode execute (`mcause=1` + exact `mtval`) |

---

## 3. AXI4-to-APB3 & 17-Channel Fabric IRQ + Timely-LSRAM Suites (`g_fabric_test_report`)

1. **Suite A — AXI4-to-APB3 Bridge & Dual-Port `RAM1K20` LSRAM (`apb_suite_passed == 1`):**
   - Verifies peripheral `ID_VERSION == 0xFAB1A650` at `0x7700_0000` (`CoreAPB3` Slot 7).
   - Executes `68` walking-1/0 and alternating control-register R/W patterns (`SCRATCH0`, `SCRATCH1`, hardware `SCRATCH_XOR`) concurrently with main AXI4 LSRAM (`0x8000_0000`) 2-beat burst instruction fetches and stack traffic.
   - Verifies clean non-blocking readback on unpopulated `CoreAPB3` Slot 8 (`0x7800_0000`).
   - Sweeps all `256` 32-bit words (`1 KB`) of the Dual-Port `RAM1K20` LSRAM (`0x7700_0400..0x7700_07FC`) with 1-wait-state `PREADY` handshaking and verifies hardware `APB_STATS`.
2. **Suite B — All 17 Fabric IRQ Channels via `MEIP` + Priority Claim + Autonomous Timer-to-LSRAM Producer (`irq_lsram_suite_passed == 1`):**
   - Stimulates and clears all `17` fabric channels individually (`0..16`), confirming `individual_irq_hit_mask == 0x0001FFFF` and `mcause == 0x8000000B` (`mcause_verified_mask == 0x0001FFFF`).
   - Asserts all `17` channels simultaneously while `mstatus.MIE == 0`, checks `mip.MEIP`, then enables `MIE` and claims one channel per ISR entry via `IRQ_CLAIM_TOP`, verifying strict descending hardware priority **`16 -> 15 -> 14 -> ... -> 1 -> 0`** (`simultaneous_prio_ok == 1`, `prio_first4_order == 0x100F0E0D`, `prio_last4_order == 0x03020100`).
   - Runs the hardware periodic timer (`4,000`-cycle period) + autonomous Port-B `RAM1K20` frame producer with 16-channel round-robin rotation across `32` consecutive `WFI` wakeups, validating every 4-word frame (`0xF00D0000 | seq`, `4,000`-cycle timestamp delta, LFSR payload, and XOR integrity tag) inside `External_IRQHandler` (`timer_frames_verified == 32`, `timer_frame_errors == 0`, `total_fabric_irqs_handled == 66`).

---

## 4. 6-Kernel Cross-Core Benchmark (`g_benchmark_report`)

Auto-detects **`72 MHz` Optimized (`CVXIF_COPRO_EN = 0`)** vs. **`45 MHz` Full `CV-X-IF` (`CVXIF_COPRO_EN = 1`)** hardware at runtime and executes the exact same 6 workload kernels and checksum (`0x64D4D6B9`) as the `CV32E40X` and `CV32A60X` reference benchmarks while capturing CVA6 `Zihpm` microarchitectural counters:

| Kernel | Workload | Live MPF300 Splash Kit (`72 MHz`, Release / Debug) | Hardware Subsystem Exercised |
| :--- | :--- | :--- | :--- |
| `k1_alu_ctrl` | Linked-list search, FSM parser & insertion sort (`11,520` ops) | `367 / 377 kops/s` (`5,110 / 5,236 ops/MHz`, `0.103 / 0.106 IPC`) | Dual-issue RV32IC integer pipeline, 8-entry scoreboard & 32-entry BHT |
| `k2_int32_matmul` | `8×8` 32-bit integer matrix multiply (`32,768` MACs) | `1,001 / 1,026 kMAC/s` (`13,908 / 14,250 MAC/MHz`, `0.111 / 0.114 IPC`) | `1`-cycle `MACC_PA` `MUL` + 64-bit 2-beat burst AXI4 instruction fetch |
| `k3_dsp_q31_fir` | `32`-tap Q1.31 fractional DSP FIR filter (`32,768` MACs) | `1,100 / 1,107 kMAC/s` (`15,285 / 15,375 MAC/MHz`, `0.128 / 0.129 IPC`) | `1`-cycle `MULH` upper-word DSP datapath + dual-ALU address/loop overlap |
| `k4_div_radix_gcd` | Euclidean GCD & base-10 radix conversion (`7,595` ops) | `1,041 / 1,122 kops/s` (`14,467 / 15,583 ops/MHz`, `0.107 / 0.115 IPC`) | Serial `DIVU`/`REMU`/`REM` + dual-ALU loop control |
| `k5_axi_mem_crc` | Sequential 32-bit LSRAM Read, Write, Copy & CRC-32 (`66,560` ops) | `2,898 / 2,827 kops/s` (`40,261 / 39,265 ops/MHz`, `16 MB/s` Rd, `19 MB/s` Wr, `18 MB/s` Copy) | `OBI -> AXI4 -> CoreAXI4Interconnect -> PF_SRAM_AHBL_AXI` + 2-entry Store Buffer |
| `k6_irq_latency` | `64` vectored CLINT `MSIP` traps | `51.2 / 50.3 kIRQ/s` (`1,325 / 1,349` cyc round-trip = `18.40 / 18.74 us`) | End-to-end 256B-vectored interrupt entry (`521` cyc), context save/restore & `mret` (`694` cyc) |

### Verified MPF300 Splash Kit Hardware Baseline (`CPU_SYS_SPLASH_OPTIMIZED` @ `72.0 MHz`)
- **`g_selftest_report` (`0x8000_FF00`):** **`0xC0FFEE00`** (`15/15` passed, `passed_mask = 0x7FFF`, `failed_mask = 0`, `8` PMP entries + `2` M-mode faults verified)
- **`g_fabric_test_report` (`0x7700_0000`):** **`0xFAB10000`** (`2/2` passed, `ID = 0xFAB1A650`, `66` fabric IRQs served, `16->0` simultaneous priority verified, `32/32` timely `RAM1K20` frames, `0` errors)
- **`g_benchmark_report` (`0x8000_FE00`):** **`0xBE4C0000`** (`combined_checksum = 0x64D4D6B9`):
  - **Release (`cv32a65x-imcb-release`):** `family_perf_score = 792`, `arch_score_per_mhz = 110`, `overall_ipc = 0.110` (`9,022,131` cycles, `1,000,994` instructions), BHT accuracy `88.5%` (`18,507 / 161,816` mispredicts)
  - **Debug (`cv32a65x-imcb-debug`):** `family_perf_score = 806`, `arch_score_per_mhz = 112`, `overall_ipc = 0.112` (`8,902,816` cycles, `1,002,376` instructions), BHT accuracy `89.9%`

> **How 64-Bit 2-Beat AXI4 Burst Fetch Eliminates Halfword Alignment Sensitivity:**
> On single-issue `cv32a60x` (32-bit single-beat OBI fetch), file-wide `-O2` register allocation shifted `k2_int32_matmul`'s inner MAC loop from `20` to `22` bytes, costing an extra 13-cycle 32-bit AXI4 fetch per iteration (`6.5%` score spread between Debug `738` and Release `693`). On `cv32a65x`, `u_instr_obi_to_axi4` fetches aligned **64-bit (`8`-byte) packets via 2-beat AXI4 `INCR` bursts**, so both `20`-byte and `22`-byte loop bodies fit within **3 bursts (`24` bytes)**—shrinking the Debug/Release spread to `< 1.8%` (`806` vs. `792`) while boosting `k2_int32_matmul` efficiency by **`+53.1%` per MHz** (`13,908` vs. `9,086 MAC/MHz`).

---

## 5. Three-Core PolarFire Comparison (`cv32e40x` vs. `cv32a60x` vs. `cv32a65x`)

All three reference designs were synthesized, placed, routed, SmartPower-profiled, and verified live on the exact same **`MPF300T-1FCG484E` Splash Kit** (`1.05V`, `-1` speed grade, Libero SoC `2025.1`, SoftConsole `v2022.2`) over the same 32-bit `CoreAXI4Interconnect` + `PF_SRAM_AHBL_AXI` LSRAM + `AXI4-to-APB3` + `CoreAPB3` + `17-IRQ/Timer/RAM1K20` SoC architecture and identical 6-kernel benchmark (`combined_checksum == 0x64D4D6B9`):

| Category / Metric (`MPF300T-1FCG484E`, `1.05V`, `-1`) | `cv32e40x` (`CPU_SYS_SPLASH_OPTIMIZED`) | `cv32a60x` (`CPU_SYS_SPLASH_OPTIMIZED`) | `cv32a65x` (`CPU_SYS_SPLASH_OPTIMIZED`) |
| :--- | :---: | :---: | :---: |
| **Microarchitecture** | 4-stage in-order (`IF/ID/EX/WB`), static branch prediction | 6-stage single-issue, 4-entry scoreboard, 32-entry BHT + 2-RAS | **6-stage dual-issue superscalar**, 8-entry speculative scoreboard, 32-BHT + 2-RAS |
| **ISA & Hardware Security** | `RV32IMC` + `Zicsr` + `Zifencei` + `Zihpm` (`0` PMP) | `RV32IMCB` (`Zba/b/c/s`) + `Zcb` + `Zicsr` + `Zifencei` + `Zihpm` + `CV-X-IF` (`0` PMP) | `RV32IMCB` (`Zba/b/c/s`) + `Zcb` + `Zicsr` + `Zifencei` + `Zihpm` + `CV-X-IF` + **`8`-Entry PMP** |
| **OBI Instruction Fetch Bus** | `32-bit` single-beat AXI4 | `32-bit` single-beat AXI4 | **`64-bit` (`2 × 32-bit` AXI4 `INCR` burst)** |
| **Verified Fabric Clock / Post-Layout $F_{\max}$** | **`108.0 MHz`** / **`127.8 MHz`** (`+1.299 ns` slack) | **`90.0 MHz`** / **`103.5 MHz`** (`+1.318 ns` slack) | **`72.0 MHz`** / **`79.2 MHz`** (`+1.124 ns` slack) |
| **Secondary (`*_ORIG`) Flavour Clock** | `78.0 MHz` *(Behavioral M-ext)* | `45.0 MHz` *(`cvxif_example_coprocessor`)* | `45.0 MHz` *(`cvxif_example_coprocessor`)* |
| **CPU Core 4LUTs** *(`% of MPF300T`)* | **`7,880` (`2.63%`)** *(`6,593` w/o trigger)* | **`14,051` (`4.69%`)** *(`12,766` w/o `Zihpm`)* | **`28,020` (`9.35%`)** *(`26,709` w/o `Zihpm`)* |
| **CPU Core DFFs** *(`% of MPF300T`)* | **`2,695` (`0.90%`)** | **`4,017` (`1.34%`)** | **`6,290` (`2.10%`)** |
| **CPU Core uSRAM / LSRAM / `MACC_PA` Math** | `0` uSRAM / `0` LSRAM / `4` Math | `12` uSRAM / `0` LSRAM / `4` Math | **`33` uSRAM** / `0` LSRAM / `4` Math |
| **CPU Wrapper (`+ DM/SBA, JTAG, CLINT, AXI4`)** | `3,384` LUT / `1,085` DFF | `3,800` LUT / `1,101` DFF | `3,615` LUT / `1,165` DFF |
| **Full RefDesign Total (`4LUT / DFF / LSRAM`)** | `14,831` (`4.95%`) / `6,417` / `17` *(33 KB)* | `22,213` (`7.42%`) / `8,370` / `33` *(65 KB)* | `35,984` (`12.01%`) / `10,721` / `33` *(65 KB)* |
| **CPU Core Dynamic Power** *(`mW` & `mW/MHz`)* | **`39.02 mW`** (`0.36 mW/MHz`) | **`50.36 mW`** (`0.56 mW/MHz`) | **`81.08 mW`** (`1.13 mW/MHz`) |
| **Full RefDesign Dynamic / Static / Total Power** | `88.01` / `120.27` / **`208.28 mW`** | `101.83` / `120.48` / **`222.32 mW`** | `125.29` / `120.48` / **`245.78 mW`** |
| **Zero-Halt Debug `SBA` (`3 KB` Live Upload Impact)** | `32/16/8b` (`14.6 KiB/s`, **`+0.006%` cyc**) | `32/16/8b` (`15.4 KiB/s`, **`0.000%` cyc**) | `32/16/8b` (`15.4 KiB/s`, **`+0.009%` cyc**) |
| **Self-Test Verification (`g_selftest_report`)** | `12/12` (`0x0FFF`, `0xC0FFEE00`) | `14/14` (`0x3FFF`, `0xC0FFEE00`) | **`15/15` (`0x7FFF`, `0xC0FFEE00`, `+8-PMP`)** |
| **Benchmark `arch_score_per_mhz` *(Release / Debug)*** | `78` | `77 / 82` | **`110 / 112` (`+43%` vs. `cv32a60x`/`40x`)** |
| **Benchmark `family_perf_score` *(Wall-Clock)*** | **`842`** (`@ 108 MHz`) | `693 / 738` (`@ 90 MHz`) | **`792 / 806` (`@ 72 MHz`, `+14%` vs. `60x`)** |
| **`k1` Integer Control (`ops/MHz`, Release)** | `3,969` (`428 kops/s`) | `3,524` (`317 kops/s`) | **`5,110` (`367 kops/s`, `+45%` vs. `60x`)** |
| **`k2` `INT32` MatMul (`MAC/MHz`, Release)** | `9,550` (`1,031 kMAC/s`) | `9,086` (`817 kMAC/s`) | **`13,908` (`1,001 kMAC/s`, `+53%` vs. `60x`)** |
| **`k3` `Q1.31` DSP FIR (`MAC/MHz`, Release)** | `9,836` (`1,062 kMAC/s`) | `11,159` (`1,004 kMAC/s`) | **`15,285` (`1,100 kMAC/s`, `+37%` vs. `60x`)** |
| **`k4` Divider / Radix / GCD (`ops/MHz`, Release)** | `9,735` (`1,051 kops/s`) | `10,358` (`932 kops/s`) | **`14,467` (`1,041 kops/s`, `+40%` vs. `60x`)** |
| **`k5` AXI4 Memory + CRC-32 (`ops/MHz`, Release)** | `30,760` (`3,322 kops/s`) | `28,833` (`2,595 kops/s`) | **`40,261` (`2,898 kops/s`, `+40%` vs. `60x`)** |
| **`k6` Vectored CLINT `MSIP` Round-Trip (`cycles`)** | `1,661` cyc (`15.38 us @ 108 MHz`; +`16` fast IRQs) | `1,360` cyc (`15.11 us @ 90 MHz`) | **`1,325` cyc (`18.40 us @ 72 MHz`)** |
