# Hardware Architecture & Memory Map

[Back to Main ReadMe](../ReadMe.md)

---

## 1. System Topology (`CPU_SYS*`)

All six SmartDesign top levels (`CPU_SYS_SPLASH_OPTIMIZED`, `CPU_SYS_SPLASH_ORIG`, `CPU_SYS_VIDEO_OPTIMIZED`, `CPU_SYS_VIDEO_ORIG`, `CPU_SYS_OPTIMIZED`, and `CPU_SYS_ORIG`) share a common processor, AXI4/APB3 interconnect, memory, JTAG debug, and fabric verification architecture:

```mermaid
flowchart LR
    CLK["Board Ref Clock<br/>50 / 27 / 148.5 MHz"] --> CCC["PF_CCC_* PLL<br/>72 MHz (Optimized) or 45 MHz (Orig)"]
    MON["PF_INIT_MONITOR /<br/>PFSOC_INIT_MONITOR"] --> RST["CORERESET_PF_C0"]
    CCC --> RST
    JTAG["COREJTAGDEBUG_C0<br/>(UJTAG <= 30 MHz TCK)"] <--> CPU["cv32a65x_pf_top<br/>Dual-Issue CVA6 + JTAG DTM + DM + CLINT + OBI-AXI4"]
    CPU -- "M_AXI_INSTR (32b, 2-beat INCR)" --> AXI["COREAXI4INTERCONNECT_C0<br/>(2 Initiators x 2 Targets)"]
    CPU -- "M_AXI_DATA (32b)" --> AXI
    AXI -- "Target 0: 0x8000_0000" --> SRAM["PF_SRAM_AHBL_AXI_C0<br/>(64 KB AXI4 LSRAM)"]
    AXI -- "Target 1: 0x7000_0000" --> A2P["cv32a65x_axi4_to_apb3<br/>(Direct AXI4-to-APB3 Bridge)"]
    A2P --> APB["COREAPB3_C0<br/>(16 x 16 MB Slots)"]
    APB -- "Slot 7: 0x7700_0000" --> FAB["cv32a65x_fab_irq_lsram_periph<br/>17 Fabric IRQs -> MEIP + Timer + 1 KB RAM1K20"]
    FAB -- "irq_i[1:0]" --> CPU
    CPU -- "ndmreset_o" --> FAB
```

---

## 2. CVA6 `cv32a65x` Dual-Issue Superscalar Profile Configuration

`src/hdl/cv32a65x_pf_config_pkg.sv` specializes upstream CVA6's **`cv32a65x`** dual-issue superscalar embedded/application profile (`MemSubsystem = MEM_OBI`, `XLEN = 32`, `SuperscalarEn = 1`, `FETCH_WIDTH = 64`, `NrIssuePorts = 2`, `NrCommitPorts = 2`, `NrALUs = 2`, `NrRgprPorts = 4`, `SpeculativeSb = 1`, `NrScoreboardEntries = 8`, `NrPMPEntries = 8`, 2-entry store buffer, 2-entry load buffer, 32-entry BHT + 2-entry RAS) for FPGA synthesis and live JTAG verification:

- **Enabled ISA Extensions:** `RV32I` + `M` (`1`-cycle `MUL`/`MULH*` via PolarFire `MACC_PA` inference + serial `serdiv`) + `C` + `B` (`Zba`, `Zbb`, `Zbc`, `Zbs`) + `Zcb` + `Zicsr` + `Zifencei` + `Zicntr` + `Zihpm` (`PerfCounterEn = 1`) + `CV-X-IF` (`CvxifEn = 1`) + **8-entry Physical Memory Protection (`NrPMPEntries = 8`, `G = 1` 8-byte granularity, `TOR` / `NAPOT` / `L = 1` M-mode enforcement)**.
- **FPGA RAM, LSU Staging & Debug Parameters:** `FpgaEn = 1`, `TechnoCut = 0` (inferable uSRAM 4-read/2-write banked GPR file, 8-entry scoreboard, dual-port instruction queue, and BHT), `NrLoadPipeRegs = 1`, `NrStorePipeRegs = 1` (standard CVA6 FPGA LSU pipeline registers isolating the 8-entry PMP comparator cone from the 8-entry dual-issue scoreboard), `DebugEn = 1` (`DmBaseAddress = 0xF000_0000`, `HaltAddress = 0x800`, `ExceptionAddress = 0x810`), `SoftwareInterruptEn = 1`, `DirectVecOnly = 0` (both Direct and 256-byte Vectored `mtvec`), `TvalEn = 1`, and `NrNonIdempotentRules = 2` (`0x0200_0000` CLINT and `0x7000_0000` APB MMIO regions).
- **Topological Staging & Tracked Synplify Patch (`src/hdl_source.tcl` & `src/patches/cva6_synplify.patch`):**
  - Concatenates all 15 interdependent SystemVerilog packages in strict topological order into `000_cva6_pkgs.sv` followed by numbered RTL modules (`001_..082_*.sv`) so synthesis and SmartDesign hierarchy passes resolve every package typedef deterministically without duplicate `include` collisions.
  - Applies a small tracked patch (`src/patches/cva6_synplify.patch`) to `ext_repos/cva6` idempotently during project creation, while hosting `CVA6Cfg` in `cv32a65x_pf_types_pkg.sv` so post-synthesis `.vm` netlists stay clean of multi-kilobit parameter strings. See **[SystemVerilog Synthesis & Hierarchy Adaptations](SYNTHESIS_ADAPTATIONS.md)** for a complete category-by-category breakdown.

---

## 3. Board Clocking, Reset, JTAG CDC & Dual Hardware Flavours

| Board | SmartDesign Roots | Reference Clock Input | Init Monitor & Reset | Fabric Clock (`GL0`) |
| :--- | :--- | :--- | :--- | :--- |
| **MPF300 Splash Kit** (`MPF300T-1FCG484E`) | `CPU_SYS_SPLASH_OPTIMIZED` / `CPU_SYS_SPLASH_ORIG` | `50 MHz` single-ended (`H7` `REF_CLK_0` -> `CLKINT`) | `PF_INIT_MONITOR_C0` (`BANK_4_VDDI_STATUS`) + `EXT_RST_N` (`N4`) | `72 MHz` (`+1.124 ns` setup slack, $F_{\max} = 79.2\text{ MHz}$) / `45 MHz` |
| **MPF300 Video Kit** (`MPF300T-1FCG1152E`) | `CPU_SYS_VIDEO_OPTIMIZED` / `CPU_SYS_VIDEO_ORIG` | `27 MHz` single-ended (`AH24` `CLK_IN` -> `CLKINT`) | `PF_INIT_MONITOR_C0` (`BANK_1_VDDI_STATUS`) + `EXT_RST_N` (`AL27`) | `72 MHz` (`1440 MHz` VCO / `20`) / `45 MHz` |
| **MPFS250 SoC Video Kit** (`MPFS250TS-1FCG1152I`) | `CPU_SYS_OPTIMIZED` / `CPU_SYS_ORIG` | `148.5 MHz` differential XCVR (`AF29`/`AF30` -> `PF_XCVR_REF_CLK_C0`) | `PFSOC_INIT_MONITOR_C0` + board `DEVRST_N` / JTAG `ndmreset` | `72 MHz` (`1440 MHz` VCO / `20`) / `45 MHz` |

1. **Optimized Core Flavour (`CVXIF_COPRO_EN = 0`, `CLINT_PRESCALER = 72`, `72.0 MHz`, `*_OPTIMIZED`):**
   - Drives a compliant CV-X-IF reject-all tie-off (`compressed_ready = 1`, `issue_ready = 1`, `register_ready = 1`, `accept = 0`) so unrecognized 16-bit and 32-bit custom instructions immediately trap cleanly with `ILLEGAL_INSTR` (`mcause = 2`) without instantiating coprocessor hardware. All three board reference oscillators (`50 MHz`, `27 MHz`, and `148.5 MHz`) synthesize an exact zero-fractional-error `72.000 MHz` fabric clock (`1440 MHz` integer PLL VCO / `20`).
2. **Full `CV-X-IF` Coprocessor Flavour (`CVXIF_COPRO_EN = 1`, `CLINT_PRESCALER = 45`, `45.0 MHz`, `*_ORIG`):**
   - Attaches upstream `cvxif_example_coprocessor` (`MADD`, `MSUB`, `NMADD`, `NMSUB`, stateful `PERM_ACC`, and multi-cycle `LONG_ADD` on `custom-3` opcode `0x7B`, `.NrRgprPorts(CVA6Cfg.X_NUM_RS)` = `2`), whose wide 3-operand combinational MAC datapath (`24 × MACC_PA` blocks) sets the `45 MHz` clock target.
   - Firmware auto-probes `CV-X-IF` and `MTIME_PRESCALER` (`72` vs. `45`) at runtime—executing the exact same `.elf` binary unchanged across both `72 MHz` and `45 MHz` bitstreams.

---

## 4. System Memory Map

| Address Range | Target Block | Description |
| :--- | :--- | :--- |
| `0x0200_0000 .. 0x0200_FFFF` | Internal `cv32a65x_clint` | `MSIP` (`+0x0000`), `MTIMECMP` (`+0x4000`), `MTIME_PRESCALER` (`+0x5000`), `MTIME` (`+0xBFF8`) |
| `0x7000_0000 .. 0x7FFF_FFFF` | `cv32a65x_axi4_to_apb3` -> `COREAPB3_C0` | 256 MB APB3 fabric peripheral window (`16 × 16 MB` slots, `0x7000_0000` .. `0x7F00_0000`) |
| `0x7700_0000 .. 0x77FF_FFFF` | `cv32a65x_fab_irq_lsram_periph` (Slot 7) | 17-channel IRQ controller (`IRQ_CLAIM_TOP` -> `MEIP`), periodic timer, scratch regs & 1 KB Dual-Port `RAM1K20` |
| `0x8000_0000 .. 0x8000_FFFF` | `PF_SRAM_AHBL_AXI_C0` (Target 0) | **64 KB** AXI4 fabric LSRAM (`.entry`, 256B-aligned `.vectors`, `.text`, `.data`, `.bss`, heap, stack & mailboxes) |
| `0xF000_0000 .. 0xF000_3FFF` | Internal `cv32a65x_debug_module` | RISC-V Debug Spec v0.13.2 Halt (`+0x800`), Exception (`+0x810`), 64-bit Park Loop, Program Buffer, `data0..1` & zero-halt System Bus Access (`SBA`) |

---

## 5. Bus Bridges & 17-Channel Fabric IRQ / LSRAM Verification Peripheral

### 64-Bit Fetch Burst, Zero-Halt `SBA` & 32-Bit Data OBI-to-AXI4 Bridges (`src/hdl/cv32a65x_obi_to_axi4.sv`, `src/hdl/cv32a65x_debug_module.sv` & `src/hdl/cv32a65x_pf_subsys.sv`)
- **64-Bit Instruction Fetch Bridge (`M_AXI_INSTR`, `READ_ONLY = 1`, `OBI_DATA_WIDTH = 64`):** Because `cv32a65x` widens `FETCH_WIDTH` to `64` bits (up to two 32-bit or four 16-bit compressed instructions per fetch packet), `u_instr_obi_to_axi4` issues **2-beat 32-bit AXI4 `INCR` bursts (`ARLEN = 8'd1`, `ARSIZE = 3'b010`)** at `{obi_addr_i[31:3], 3'b000}`, latches Beat 0 into `rdata_lo_q`, and returns the full 64-bit block `{beat1_rdata, rdata_lo_q}` on Beat 1—keeping the external SoC AXI4 crossbar and LSRAM 32-bit (100% identical to `cv32e40x` and `cv32a60x`) while delivering two 32-bit words in one amortized AXI4 burst (`+1` beat cycle instead of a second `~13`-cycle crossbar round-trip). Speculative `obi_fetch_flush` cancellation (`flush_presented`) and 1-cycle 64-bit Debug Module ROM fetches (`0xF000_0000..0xF000_3FFF`) are handled in-order.
- **RISC-V v0.13.2 System Bus Access (`SBA`) & Anti-Starvation Store-Priority Arbiter (`M_AXI_DATA`, `READ_ONLY = 0`, `OBI_DATA_WIDTH = 32`):** Arbitrates CVA6's separate `obi_store` and `obi_load` ports alongside the Debug Module's 32-bit `SBA` master (`DMI_SBCS = 0x38` -> `0x2004_0407`, `DMI_SBADDRESS0 = 0x39`, `DMI_SBDATA0 = 0x3C`; `sbversion = 1`, `32/16/8-bit` byte-lane steering, `sbreadonaddr`, `sbreadondata`, `sbautoincrement`, `sbbusyerror` W1C, and `sberror` alignment/bus/DM-region protection). Strict store-before-load draining commits in-flight stores before younger loads issue while preserving 2-slot load IDs (`NrLoadBufEntries = 2`); `SBA` takes idle Data-OBI cycles by default and uses a 16-cycle anti-starvation timer (`< 60` cycles bounded wait) when dual-issue store/load buffers saturate `M_AXI_DATA` continuously—enabling live chunk uploads and MMIO/CLINT telemetry (`~15.4–16.7 KiB/s` at `6 MHz` `TCK`) with `0` CPU halts and `< 0.01%` CPU cycle overhead.
- **Direct AXI4-to-APB3 Bridge (`src/hdl/cv32a65x_axi4_to_apb3.v`):** Single-clock registered bridge (`137` 4LUTs, `131` DFFs) supporting `PREADY` wait states, `PSLVERR` propagation, and a `1,024`-cycle APB timeout watchdog.

### Fabric 17-IRQ Aggregator, Timer & Dual-Port LSRAM Peripheral (`src/hdl/cv32a65x_fab_irq_lsram_periph.v`)
Mapped at `CoreAPB3` Slot 7 (`0x7700_0000`). Aggregates **17 independent fabric interrupt channels** (`[15:0]` rotating/general channels + `[16]` dedicated external channel) onto `irq_i[0]` (`MEIP` `0x8000_000B`) with deterministic hardware priority encoding via `IRQ_CLAIM_TOP` (`16 -> 15 -> ... -> 0`):

| Offset | Register | Access | Function |
| :---: | :--- | :---: | :--- |
| `0x000` | `ID_VERSION` | RO | Fixed magic identifier `0xFAB1_A650` |
| `0x004` | `SCRATCH0` | R/W | 32-bit APB control/data test register 0 |
| `0x008` | `SCRATCH1` | R/W | 32-bit APB control/data test register 1 |
| `0x00C` | `SCRATCH_XOR` | RO | Hardware combinational verification `(~SCRATCH0) ^ SCRATCH1` |
| `0x010` | `IRQ_ENABLE` | R/W | Enable mask for fabric channels `[16:0]` |
| `0x014` | `IRQ_PENDING` | RO | Latched pending mask (`0x0001_FFFF` max) |
| `0x018` | `IRQ_FORCE_SET` | W1S | Write-1-to-Set any subset of `[16:0]` simultaneously |
| `0x01C` | `IRQ_CLEAR` | W1C | Write-1-to-Clear pending interrupt channels `[16:0]` |
| `0x020` | `TMR_CTRL` | R/W | `[0]` `timer_en`, `[1]` `auto_lsram_en`, `[2]` `rotate_irq_en`, `[3]` `oneshot_en`, `[31]` `soft_rst` |
| `0x024` | `TMR_PERIOD` | R/W | Timer reload period in `PCLK` cycles (`min 8`) |
| `0x028` | `TMR_COUNT` | RO | Live 32-bit timer counter |
| `0x02C` | `PRODUCER_SEQ` | RO | Total 4-word LSRAM frames produced by the autonomous timer |
| `0x030` | `LAST_FRAME_IDX` | RO | Most recently committed 4-word frame slot (`0..63`) |
| `0x034` | `FREE_CYCLE_LO` | RO | Free-running 32-bit `PCLK` cycle counter |
| `0x038` | `APB_STATS` | RO | `[15:0]` APB write count, `[31:16]` APB read count |
| `0x03C` | `IRQ_CLAIM_TOP` | RO | `[31]` `any_active`, `[28:24]` highest-priority active channel ID (`16..0`), `[16:0]` active mask |
| `0x400..0x7FC` | `FAB_LSRAM` | R/W | **1 KB (`256 × 32-bit`) Dual-Port `RAM1K20`** (Port A: 1-wait-state APB3 R/W; Port B: autonomous timer frame producer) |

---

## 6. Post-Layout Resource Utilization, Timing & Power Estimation

Measured from a clean post-layout build of **`CPU_SYS_SPLASH_OPTIMIZED`** on **`MPF300T-1FCG484E`** (`1.05V`, `-1` speed grade, `EXT` `0..100 °C`, `72.0 MHz` fabric clock, `50.0 MHz` reference clock, `30.0 MHz` JTAG `TCK`) using **Libero SoC `2025.1`** (`SYNTHESIZE`, `PLACEROUTE`, `VERIFYTIMING`, and `VERIFYPOWER` per-instance analysis).

### 6.1 Summary Split: CPU Core vs. Wrapper vs. Rest of Reference Design

| Partition | 4LUT *(`% of MPF300T`)* | DFF *(`% of MPF300T`)* | uSRAM (`64×12`) | LSRAM (`20K`) | Math (`18×18`) | PLL / Globals | Dynamic Power (`@ 72 MHz`) | Share of Dynamic |
| :--- | :---: | :---: | :---: | :---: | :---: | :---: | :---: | :---: |
| **1. CVA6 CPU Core (`i_cva6`)** | **`28,020` (`9.35%`)** | **`6,290` (`2.10%`)** | **`33` (`1.19%`)** | **`0`** | **`4` (`0.43%`)** | `0` | **`81.08 mW`** *(`1.13 mW/MHz`)* | **`64.7%`** |
| *— Core without `Zihpm` counters (`PerfCounterEn=0`)* | *`26,709` (`8.92%`)* | *`5,858` (`1.96%`)* | *`32` (`1.15%`)* | *`0`* | *`4` (`0.43%`)* | *`0`* | *`78.44 mW` (`1.09 mW/MHz`)* | *`62.6%`* |
| **2. CPU Wrapper (`cv32a65x_pf_top` extras: DM/SBA + CLINT + AXI4)** | **`3,615` (`1.21%`)** | **`1,165` (`0.39%`)** | **`0`** | **`0`** | **`0`** | `1` Global | **`10.40 mW`** *(`0.14 mW/MHz`)* | **`8.3%`** |
| *Subtotal: Drop-in `cv32a65x_pf_top` HDL+ Core (`1 + 2`)* | *`31,635` (`10.56%`)* | *`7,455` (`2.49%`)* | *`33` (`1.19%`)* | *`0`* | *`4` (`0.43%`)* | *`1` Global* | *`91.48 mW` (`1.27 mW/MHz`)* | *`73.0%`* |
| **3. Rest of Reference Design** *(Bus, 65 KB LSRAM, APB, IRQ, PLL)* | **`4,349` (`1.45%`)** | **`3,266` (`1.09%`)** | **`4` (`0.14%`)** | **`33` (`3.47%`)** | **`0`** | `1` PLL, `6` Globals | **`33.81 mW`** *(`0.47 mW/MHz`)* | **`27.0%`** |
| **Full Reference Design (`1 + 2 + 3`)** | **`35,984` (`12.01%`)** | **`10,721` (`3.58%`)** | **`37` (`1.33%`)** | **`33` (`3.47%`)** | **`4` (`0.43%`)** | **`1` PLL, `7` Globals** | **`125.29 mW`** *(`1.74 mW/MHz`)* | **`100.0%`** |

### 6.2 Detailed Module-by-Module Breakdown

#### A. Inside the Dual-Issue Superscalar CVA6 CPU Core (`i_cva6`)

| CVA6 Pipeline Stage / Unit | 4LUT *(Fabric + Ifc)* | DFF *(Fabric + Ifc)* | uSRAM | Math (`18×18`) | Dynamic Power (`mW`) | Role |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **`issue_stage_i`** *(8-Entry Dual-Issue Scoreboard & 4R/2W FPGA GPR File)* | `9,514` *(`9,226 + 288`)* | `2,093` *(`1,805 + 288`)* | `24` | `0` | `20.76 mW` | 8-entry speculative dual-issue scoreboard, 4× RAW hazard checkers & 4-read/2-write uSRAM GPR file (`24` uSRAM) |
| **`ex_stage_i`** *(2× `RV32IB` ALUs, `i_mult`, `serdiv`, 8-PMP `lsu_i`, `branch_unit`)* | `7,627` *(`7,483 + 144`)* | `1,330` *(`1,186 + 144`)* | `0` | `4` | `19.96 mW` | Dual `RV32I + Zba/b/c/s` ALUs, `MACC_PA` multiplier & serial divider, 8-entry PMP + pipelined 2-store-buffered LSU & branch unit |
| **`i_frontend`** *(64b Fetch, 8-PMP Check, Realigner, Dual Queue, 32-BHT & RAS)* | `5,779` *(`5,683 + 96`)* | `1,291` *(`1,195 + 96`)* | `8` | `0` | `16.01 mW` | Dual-slot instruction queue (`6` uSRAM), 64-bit `+2` realigner, 32-entry BHT + 2-entry RAS (`2` uSRAM) & 8-entry fetch PMP |
| **`id_stage_i`** *(Dual `RV32C`/`Zcb` Expanders + Dual `RV32IMCB` Decoders)* | `2,032` | `406` | `0` | `0` | `4.25 mW` | 2× 16-bit RVC/`Zcb` expanders, 2× `RV32IMCB` decoders & dual-slot ID registers |
| **`csr_regfile_i`** *(M-Mode / Debug CSRs, 8-Entry PMP CSRs, `mtvec` & `WFI`)* | `1,604` | `738` | `0` | `0` | `4.41 mW` | `mstatus`, 256B-vectored `mtvec`, `pmpcfg0..1`, `pmpaddr0..7`, `mepc`, `mcause`, `mtval`, `mcycle`, `minstret`, `dcsr`/`dpc` |
| **`perf_counters_i`** *(`RVZihpm = 1`, `mhpmcounter3..8`)* | `1,311` *(`1,299 + 12`)* | `432` *(`420 + 12`)* | `1` | `0` | `2.64 mW` | 6 programmable 64-bit hardware performance counters & dual-commit event accumulators |
| **`commit_stage_i` + `controller_i` + `cva6_obi_adapter`** | `153` | `0` | `0` | `0` | `0.07 mW` | Dual-port in-order retirement, precise exception commit & pipeline flush controller |
| **Core Inter-Stage Routing Nets** | — | — | — | — | `12.98 mW` | Dual-issue operand, forwarding, writeback & control buses inside `i_cva6_pipeline` |
| **Total `i_cva6` Core** | **`28,020` (`9.35%`)** | **`6,290` (`2.10%`)** | **`33`** | **`4` (`0.43%`)** | **`81.08 mW`** | **Standalone dual-issue `cv32a65x` (`RV32IMCB + Zcb + 8-PMP`) processor core** |

#### B. CPU Wrapper Modules Inside `cv32a65x_pf_top`

| Wrapper Module (`src/hdl/`) | 4LUT | DFF | LSRAM | Dynamic Power (`mW`) | Role |
| :--- | :---: | :---: | :---: | :---: | :--- |
| **`u_jtag_dtm` + `u_debug_module` *(with `SBA`)*** | `2,534` *(`190 + 2,344`)* | `792` *(`173 + 619`)* | `0` | `5.00 mW` | IEEE 1149.1 TAP, 4-phase CDC, 64-bit-fetch RISC-V v0.13.2 Execution-Based Debug Module (`0xF000_0000`) & 32-bit zero-halt `SBA` |
| **`u_clint`** | `805` | `227` | `0` | `1.99 mW` | Memory-mapped 64-bit `MTIME`, `MTIMECMP`, `MTIME_PRESCALER`, and `MSIP` (`0x0200_0000`) |
| **`u_instr_obi_to_axi4` (`64b->2×32b`) + `u_data_obi_to_axi4` + Store/Load/`SBA` Arbiter** | `276` *(`102 + 29 + 145`)* | `146` *(`62 + 74 + 10`)* | `0` | `3.41 mW` | 2-beat burst Fetch & single-beat Data OBI v1.5 to 32-bit AXI4 bridges, store-priority / 16-cycle anti-starvation `SBA` arbiter & AXI nets |
| **Total CPU Wrapper Extras** | **`3,615` (`1.21%`)** | **`1,165` (`0.39%`)** | **`0`** | **`10.40 mW`** | **Optional built-in debug/`SBA`, timer & AXI4 bridge layer (`INTERNAL_JTAG_DM=1`, `INTERNAL_CLINT=1`)** |

#### C. Rest of the Reference Design SoC

| Reference Design Block | 4LUT *(Fabric + Ifc)* | DFF *(Fabric + Ifc)* | uSRAM | LSRAM (`20K`) | Dynamic Power (`mW`) | Role |
| :--- | :---: | :---: | :---: | :---: | :---: | :--- |
| **`PF_CCC_SPLASH_FAST_0`** *(PLL + Global Clock Tree)* | `0` | `0` | `0` | `0` | `15.54 mW` | `50 MHz -> 72 MHz` PLL (`1` of `8`, `1440 MHz` VCO / `20`) & chip-wide `GL0` clock distribution |
| **`PF_SRAM_AHBL_AXI_C0_0`** | `1,736` *(`584 + 1,152`)* | `1,315` *(`163 + 1,152`)* | `0` | `32` | `10.57 mW` | `64 KB` main AXI4 fabric LSRAM (`0x8000_0000..0x8000_FFFF`, supporting back-to-back 2-beat fetch bursts) |
| **`COREAXI4INTERCONNECT_C0_0`** | `1,225` *(`1,177 + 48`)* | `1,287` *(`1,239 + 48`)* | `4` | `0` | `3.80 mW` | `2` Initiators × `2` Targets 32-bit AXI4 crossbar with register slices |
| **`cv32a65x_fab_irq_lsram_periph_0`** | `997` *(`961 + 36`)* | `499` *(`463 + 36`)* | `0` | `1` | `2.47 mW` | 17-channel IRQ aggregator (`IRQ_CLAIM_TOP` -> `MEIP`), periodic timer & `1 KB` Dual-Port `RAM1K20` |
| **`cv32a65x_axi4_to_apb3_0` + `COREAPB3_C0_0`** | `139` *(`137 + 2`)* | `131` | `0` | `0` | `0.62 mW` | Direct registered AXI4-to-APB3 master bridge + 16-slot APB3 decoder |
| **`COREJTAGDEBUG_C0_0` + `CORERESET_PF` + `PF_INIT_MONITOR` + I/O** | `252` | `34` | `0` | `0` | `0.81 mW` | `UJTAG` wrapper, power-on reset synchronizer, `50 MHz` `REF_CLK_0` I/O & top nets |
| **Total Rest of Reference Design** | **`4,349` (`1.45%`)** | **`3,266` (`1.09%`)** | **`4`** | **`33` (`3.47%`)** | **`33.81 mW`** | **SoC interconnect, memories, APB test peripheral, clocking & reset** |

### 6.3 Multi-Corner Post-Layout Timing (`SmartTime`, `0..100 °C`, `1.0185..1.0815 V`)

| Clock Domain | Target Frequency | Period | Worst Setup Slack (`slow_lv_ht` / `slow_lv_lt`) | Worst Hold Slack (`fast_hv_lt`) | Post-Layout $F_{\max}$ |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **`PF_CCC_SPLASH_FAST_0/.../OUT0`** *(Fabric `GL0`)* | `72.00 MHz` | `13.889 ns` | **`+1.124 ns`** (`slow_lv_ht`) | **`+0.065 ns`** (`fast_hv_lt`) | **`79.2 MHz`** (`12.630 ns`) |
| **`TCK`** *(JTAG `UJTAG`)* | `30.00 MHz` | `33.330 ns` | **`+6.181 ns`** (`slow_lv_lt`) | **`+0.081 ns`** (`fast_hv_lt`) | `> 36.8 MHz` |

### 6.4 Device-Wide SmartPower Summary by Type & Supply Rail (`VERIFYPOWER`, Typical / Active)

#### Breakdown by Functional Type

| Category | Power (`mW`) | Share of Total |
| :--- | :---: | :---: |
| **Core Static (`1.05V VDD` die-wide leakage)** | `120.032 mW` | `48.8%` |
| **Other Rails Static** | `0.450 mW` | `0.2%` |
| *Subtotal: Device Static Power* | *`120.482 mW`* | *`49.0%`* |
| **Net Switching** | `79.812 mW` | `32.5%` |
| **Gate / Register Logic** | `38.028 mW` | `15.5%` |
| **Memory (`33` LSRAM + `37` uSRAM blocks)** | `5.534 mW` | `2.3%` |
| **DSP (`4 × MACC_PA`)** | `1.554 mW` | `0.6%` |
| **I/O** | `0.365 mW` | `0.1%` |
| *Subtotal: Design Dynamic Power (`@ 72 MHz`)* | *`125.293 mW`* | *`51.0%`* |
| **Total On-Chip Power** | **`245.775 mW`** | **`100.0%`** |

#### Breakdown by Supply Rail

| Supply Rail | Nominal Voltage | Current (`mA`) | Power (`mW`) |
| :--- | :---: | :---: | :---: |
| **`VDD`** *(Core Fabric, SRAM & DSP)* | `1.050 V` | `214.022 mA` | `224.723 mW` |
| **`VDD25`** *(PLL / Corner Analog)* | `2.500 V` | `8.101 mA` | `20.252 mW` |
| **`VDD18`** | `1.800 V` | `0.250 mA` | `0.450 mW` |
| **`VDDAUX`** | `2.500 V` | `0.140 mA` | `0.351 mW` |
| **`VDDI 3.3`** *(Bank 4 Clock/Reset Inputs)* | `3.300 V` | `0.000 mA` | `0.000 mW` |

---

## 7. Potential Microarchitectural & Timing Optimizations

1. **Scoreboard & Dual-ALU Writeback Critical Path (`80.35 MHz` Ceiling):**
   - With `NrLoadPipeRegs = 1` and `NrStorePipeRegs = 1` isolating the 8-entry PMP comparator path, the critical setup path (`12.446 ns` min period) runs from dual-ALU execution (`alu_valid_q -> alu_i/gen_alu2.alu2_i`) into the 8-entry dual-issue speculative scoreboard (`i_scoreboard/mem_sbe_q`), where two concurrent writeback ports arbitrate and forward across 8 in-flight entries and 4 read operand ports.
   - Reducing `NrScoreboardEntries` from `8` to `6` or `4` (or disabling `Zbc` carry-less multiply on `alu2_i` if only one ALU needs `Zbc`) noticeably shrinks the dual-issue forwarding crossbar and lifts $F_{\max}$ toward `85–90 MHz`.
2. **Native 64-Bit Instruction Memory Port or L1 I-Cache (`MEM_LEGACY`):**
   - While `u_instr_obi_to_axi4`'s 2-beat 32-bit AXI4 `INCR` burst already fetches a full 64-bit instruction packet (`2` words / up to `4` RVC instructions) per crossbar transaction—nearly doubling sustained IPC/MHz compared to `cv32a60x`'s single-beat 32-bit fetch—uncached OBI fetch latency over the shared AXI4 crossbar (~14 cycles per 64-bit burst) still keeps the dual-issue backend fetch-bound on sequential code. Pairing `cv32a65x` with CVA6's L1 I-Cache/D-Cache subsystem or a dedicated 64-bit dual-port instruction LSRAM allows sustained `> 1.0 IPC` dual-issue execution.
3. **Pipelining `cvxif_example_coprocessor` (`copro_alu.sv`) in `*_ORIG`:**
   - Sharing a single 3-stage pipelined `32×32` `MACC_PA` multiplier across `copro_alu.sv`'s existing 16-cycle countdown (`cnt == 3..1`) cuts coprocessor DSP usage from `28` to `8` `MACC_PA` blocks and brings `CVXIF_COPRO_EN = 1` builds up to the `72 MHz` core clock frequency.
