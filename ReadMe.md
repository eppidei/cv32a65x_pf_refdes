# CVA6 (`cv32a65x`) Dual-Issue Superscalar PolarFire & PolarFire SoC Reference Design

Turnkey FPGA and bare-metal firmware reference design for the [OpenHW Foundation](https://github.com/openhwfoundation) **CVA6** RISC-V processor, **`cv32a65x`** dual-issue superscalar profile (`SuperscalarEn = 1`, `FETCH_WIDTH = 64`, `NrIssuePorts = 2`, `NrCommitPorts = 2`, `NrALUs = 2`, `NrScoreboardEntries = 8`, `NrPMPEntries = 8`, `RV32IMCB` [`Zba/Zbb/Zbc/Zbs`] + `Zcb` + `Zicsr` + `Zifencei` + `Zicntr` + `Zihpm` + `CV-X-IF`, `MEM_OBI`), across **PolarFire** and **PolarFire SoC** evaluation kits, automated end-to-end with **Libero SoC 2025.1** and **SoftConsole v2022.2**.

---

## Quick Start

Run from **PowerShell** or **Command Prompt** in the repository root (no GUI required):

```powershell
# Build default target (MPF300 Splash Kit @ 72 MHz) + SoftConsole Debug & Release firmware
.\build.bat

# Build another board or CV-X-IF coprocessor flavour
.\build.bat cfg:BuildCfg_mpf300_video
.\build.bat cfg:BuildCfg_mpfs250_video
.\build.bat cfg:BuildCfg_mpf300_splash_orig

# Create Libero project (with board *_OPTIMIZED & *_ORIG CPU_SYS* SmartDesigns loaded) + build firmware, skipping Synth/P&R
.\build.bat SKIP_BUILD SKIP_PROG

# Compile SoftConsole firmware headlessly only (.elf and .hex)
.\build.bat ONLY_SC
```

---

## Supported Boards & Configurations

Every build loads only the **`*_OPTIMIZED`** (`72 MHz`, dual-issue core with compliant CV-X-IF reject-all tie-off) and **`*_ORIG`** (`45 MHz`, with `cvxif_example_coprocessor` attached) SmartDesign pair for the selected board into `build/*.prjx` (`project.recursive_tops`) and sets the active target root automatically.

| Board | Device (`1.05V`) | Ref Clock | Hardware Flavour | Active Root | CLI Command |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **MPF300 Splash Kit** *(Default)* | `MPF300T-1FCG484E` | `50 MHz` | **Optimized Dual-Issue Core (`72 MHz`)** | `CPU_SYS_SPLASH_OPTIMIZED` | `.\build.bat` |
| **MPF300 Splash Kit** | `MPF300T-1FCG484E` | `50 MHz` | Full `CV-X-IF` Coprocessor (`45 MHz`) | `CPU_SYS_SPLASH_ORIG` | `.\build.bat cfg:BuildCfg_mpf300_splash_orig` |
| **MPF300 Video Kit** | `MPF300T-1FCG1152E` | `27 MHz` | **Optimized Dual-Issue Core (`72 MHz`)** | `CPU_SYS_VIDEO_OPTIMIZED` | `.\build.bat cfg:BuildCfg_mpf300_video` |
| **MPF300 Video Kit** | `MPF300T-1FCG1152E` | `27 MHz` | Full `CV-X-IF` Coprocessor (`45 MHz`) | `CPU_SYS_VIDEO_ORIG` | `.\build.bat cfg:BuildCfg_mpf300_video_orig` |
| **MPFS250 SoC Video Kit** | `MPFS250TS-1FCG1152I` | `148.5 MHz` | **Optimized Dual-Issue Core (`72 MHz`)** | `CPU_SYS_OPTIMIZED` | `.\build.bat cfg:BuildCfg_mpfs250_video` |
| **MPFS250 SoC Video Kit** | `MPFS250TS-1FCG1152I` | `148.5 MHz` | Full `CV-X-IF` Coprocessor (`45 MHz`) | `CPU_SYS_ORIG` | `.\build.bat cfg:BuildCfg_mpfs250_video_orig` |

---

## Resource Utilization & Power Estimation (CPU vs. Reference Design)

Post-layout metrics on **`MPF300T-1FCG484E`** (`CPU_SYS_SPLASH_OPTIMIZED`, `1.05V`, `-1` speed grade, `72.0 MHz` fabric clock, `30.0 MHz` JTAG `TCK`, Libero SoC `2025.1` production data), separating the **Dual-Issue CVA6 CPU Core (`i_cva6`)**, the **CPU Subsystem Wrapper** (built-in 64-bit-fetch RISC-V v0.13.2 Debug Module with zero-halt System Bus Access `SBA`, JTAG DTM, 64-bit CLINT, store-priority / anti-starvation data arbiter, 2-beat burst fetch & single-beat data OBI-to-AXI4 bridges inside `cv32a65x_pf_top`), and the **Rest of the Reference Design** (`2×2` AXI4 crossbar, `64 KB` AXI4 LSRAM, AXI4-to-APB3 bridge, `CoreAPB3`, 17-channel IRQ / Timer / `1 KB` LSRAM peripheral, PLL, Reset & `UJTAG`):

| Metric (`MPF300T`, `1.05V`, `72 MHz`) | CPU Core (`i_cva6`) | CPU Wrapper (`+ DM/SBA, CLINT, AXI4`) | Rest of Reference Design *(Bus, 65 KB LSRAM, APB, IRQ, PLL)* | Full Reference Design Total (`% of MPF300T`) |
| :--- | :---: | :---: | :---: | :---: |
| **4LUT** *(Fabric + Interface)* | **`28,020`** (`9.35%`)\* | `3,615` (`1.21%`) | `4,349` (`1.45%`) | **`35,984 / 299,544` (`12.01%`)** |
| **DFF** *(Fabric + Interface)* | **`6,290`** (`2.10%`) | `1,165` (`0.39%`) | `3,266` (`1.09%`) | **`10,721 / 299,544` (`3.58%`)** |
| **LSRAM (`18K/20K` blocks)** | **`0`** (`0.00%`) | `0` (`0.00%`) | `33` (`3.47%`) | **`33 / 952` (`3.47%`)** |
| **uSRAM (`64×12` blocks)** | **`33`** (`1.19%`) | `0` (`0.00%`) | `4` (`0.14%`) | **`37 / 2,772` (`1.33%`)** |
| **Math (`MACC_PA` `18×18` DSP)** | **`4`** (`0.43%`) | `0` (`0.00%`) | `0` (`0.00%`) | **`4 / 924` (`0.43%`)** |
| **PLL / H-Chip Globals** | **`0`** | `1` Global | `1` PLL, `6` Globals | **`1 / 8` PLL (`12.50%`), `7 / 48` (`14.58%`)** |
| **SmartPower Dynamic (`@ 72 MHz`)** | **`81.08 mW`** (`1.13 mW/MHz`) | `10.40 mW` (`0.14 mW/MHz`) | `33.81 mW` (`0.47 mW/MHz`) | **`125.29 mW`** (`1.74 mW/MHz`, `51.0%`) |
| **SmartPower Static** *(Die-wide)* | — | — | — | **`120.48 mW`** (`49.0%`) |
| **SmartPower Total On-Chip** | — | — | — | **`245.78 mW`** (`100.0%`) |

> \* `i_cva6` includes the 6 programmable `Zihpm` event counters (`perf_counters_i`: `1,311` 4LUTs, `432` DFFs, `1` uSRAM, `2.64 mW`) and 8-entry M-mode PMP (`pmp_data_if` + `pmp_fetch_check`: `628` combinational 4LUTs + CSRs); without `Zihpm` counters (`PerfCounterEn = 0`), the standalone dual-issue `RV32IMCB + Zcb + 8-PMP` core uses **`26,709` 4LUTs (`8.92%`)**, **`5,858` DFFs (`1.96%`)**, and **`78.44 mW`** dynamic power. Post-layout multi-corner timing at `72.0 MHz` closes with **`+1.124 ns` setup slack** ($F_{\max} = 79.2\text{ MHz}$, `12.630 ns` min period) and **`+0.065 ns` hold slack** (`0` violations across all corners).

See **[Hardware Architecture & Memory Map](docs/ARCHITECTURE.md#6-post-layout-resource-utilization-timing--power-estimation)** for the stage-by-stage resource, timing, and SmartPower rail breakdown.

---

## PolarFire Processor Family Comparison (`cv32e40x` vs. `cv32a60x` vs. `cv32a65x`)

Measured on the same **`MPF300T-1FCG484E` Splash Kit** over the same 32-bit AXI4/APB3 SoC fabric and 6-kernel benchmark (`0x64D4D6B9`):

| Metric (`MPF300T`, `1.05V`, `-1`) | `cv32e40x` *(4-Stage In-Order)* | `cv32a60x` *(6-Stage Single-Issue)* | `cv32a65x` *(6-Stage Dual-Issue Superscalar)* |
| :--- | :---: | :---: | :---: |
| **ISA & PMP** | `RV32IMC` (`0` PMP) | `RV32IMCB` + `Zcb` + `CV-X-IF` (`0` PMP) | `RV32IMCB` + `Zcb` + `CV-X-IF` + **`8`-Entry PMP** |
| **Clock / Post-Layout $F_{\max}$** | `108 MHz` / `127.8 MHz` | `90 MHz` / `103.5 MHz` | **`72 MHz` / `79.2 MHz`** |
| **CPU Core (`4LUT / DFF / uSRAM / Math`)** | `7,880` / `2,695` / `0` / `4` | `14,051` / `4,017` / `12` / `4` | **`28,020` / `6,290` / `33` / `4`** |
| **CPU Core Dynamic Power** | `39.02 mW` (`0.36 mW/MHz`) | `50.36 mW` (`0.56 mW/MHz`) | **`81.08 mW` (`1.13 mW/MHz`)** |
| **Zero-Halt Debug `SBA`** | `32/16/8b` (`< 0.01%` CPU impact) | `32/16/8b` (`< 0.01%` CPU impact) | **`32/16/8b` (`< 0.01%` CPU impact)** |
| **Benchmark `arch_score_per_mhz` *(Rel / Dbg)*** | `78` | `77 / 82` | **`110 / 112` (`+43%` per MHz)** |
| **Benchmark `family_perf_score` *(Wall-Clock)*** | **`842`** (`@ 108 MHz`) | `693 / 738` (`@ 90 MHz`) | **`792 / 806` (`@ 72 MHz`, `+14%` vs. `60x`)** |

See **[CPU Self-Test, Fabric IRQ Suite & Benchmark](docs/SELFTEST_AND_BENCHMARK.md#5-three-core-polarfire-comparison-cv32e40x-vs-cv32a60x-vs-cv32a65x)** for the full per-kernel and microarchitectural comparison.

---

## Documentation

- **[Hardware Architecture & Memory Map](docs/ARCHITECTURE.md)** — `CPU_SYS*` topology, CVA6 `cv32a65x` dual-issue superscalar & 8-entry PMP configuration, `72 MHz` Optimized vs. `45 MHz` `CV-X-IF` flavours, 64-bit 2-beat AXI4 burst fetch & store-priority data bridges, memory map, 17-channel IRQ / Timer / `RAM1K20` peripheral, and full resource/power breakdown.
- **[SystemVerilog Synthesis & Hierarchy Adaptations](docs/SYNTHESIS_ADAPTATIONS.md)** — Technical summary of topological package staging, `cva6_synplify.patch` adaptations, superscalar/64-bit fetch/LSU staging adaptations, package-scoped `.vm` netlist compactness, and Verilog-2001 SmartDesign packaging.
- **[Firmware, HAL & SoftConsole Guide](docs/FIRMWARE_AND_HAL.md)** — `cv32a65x_hal` reference, 256-byte aligned vectored `mtvec` trap table, 8-entry PMP CSR helpers, zero-modification compatibility with `ext_repos/platform` (`miv_rv32_hal`), `.insn` bit-manip / `Zcb` / `CV-X-IF` encoders, and OpenOCD/GDB hardware debugging.
- **[CPU Self-Test, Fabric IRQ Suite & Benchmark](docs/SELFTEST_AND_BENCHMARK.md)** — 15-suite `RV32IMCB + Zcb + CV-X-IF + 8-PMP` architectural self-test (`g_selftest_report`), AXI4-to-APB3 & 17-IRQ/LSRAM suite (`g_fabric_test_report`), 6-kernel cross-core benchmark (`g_benchmark_report`), Splash Kit live silicon results, and 3-core PolarFire comparison.
- **[Build Automation & Git Workflow](docs/BUILD_AUTOMATION.md)** — `BuildCfg` customization, CLI flags, topological CVA6 SystemVerilog staging & patch workflow, switching between a board's `*_OPTIMIZED` and `*_ORIG` SmartDesigns in Libero GUI, and pinned Git submodule / `scripts/` subtree management.

---

## Repository Layout

```text
cv32a65x_pf_refdes/
├── build.bat / build.sh       # Turnkey headless CLI launchers (Libero + SoftConsole)
├── docs/                      # Architecture, synthesis, HAL, self-test/benchmark, and build guides
├── scripts/                   # LiberoScript automation framework (git subtree)
├── ext_repos/                 # Pinned upstream Git submodules (cva6 & platform)
├── src/
│   ├── BuildCfg*.tcl          # Default Splash Kit config + per-board/flavour BuildCfg files
│   ├── CPU_SYS*_recursive.tcl # Hierarchical SmartDesign builders (board *_OPTIMIZED & *_ORIG loaded per target)
│   ├── hdl_source.tcl         # Idempotent patch check + topological CVA6 SV package/RTL staging
│   ├── patches/               # Tracked Synplify Pro SystemVerilog compatibility patch for CVA6
│   ├── components/            # SmartDesign, IP core, and HDL+ core Tcl scripts
│   ├── hdl/                   # PolarFire CVA6 subsystem, 64b/32b OBI->AXI4, JTAG DTM/DM, CLINT & APB/IRQ RTL
│   ├── constraints/           # Board I/O PDCs & shared 30 MHz JTAG CDC SDC
│   └── softconsole/           # Portable cv32a65x_hal (fw/) & cv32a65x-cpu-selftest CDT project
├── build/                     # Generated Libero .prjx hardware project (git-ignored)
└── sc_workspace/              # Generated SoftConsole workspace, ready to open in GUI (git-ignored)
```
