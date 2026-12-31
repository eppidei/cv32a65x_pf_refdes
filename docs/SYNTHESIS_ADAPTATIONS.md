# SystemVerilog Synthesis & Hierarchy Adaptations

[Back to Main ReadMe](../ReadMe.md)

---

## Overview

Upstream **OpenHW CVA6** is authored as a highly parameterized, single-source SystemVerilog-2012/2017 codebase supporting 32-bit and 64-bit profiles, single-issue and dual-issue superscalar pipelines, configurable PMP/caches/MMU/hypervisor/FPU subsystems, and nested package-derived types.

To integrate the **`cv32a65x`** dual-issue superscalar profile (`SuperscalarEn = 1`, `FETCH_WIDTH = 64`, `NrIssuePorts = 2`, `NrCommitPorts = 2`, `NrALUs = 2`, `NrRgprPorts = 4`, `NrScoreboardEntries = 8`, `NrPMPEntries = 8`, `RV32IMCB` + `Zcb` + `Zicsr` + `Zifencei` + `Zicntr` + `Zihpm` + `CV-X-IF`, `MEM_OBI`) seamlessly into the **Libero SoC / Synplify Pro** FPGA flow—without altering architectural behavior or editing upstream repositories manually—this reference design combines:

1. **Automated topological package and RTL staging** in [`src/hdl_source.tcl`](../src/hdl_source.tcl)
2. **A tracked, idempotent compatibility patch** in [`src/patches/cva6_synplify.patch`](../src/patches/cva6_synplify.patch) (`26` files across `ext_repos/cva6`)
3. **Superscalar & 64-bit fetch subsystem wrappers** in [`src/hdl/cv32a65x_pf_config_pkg.sv`](../src/hdl/cv32a65x_pf_config_pkg.sv), [`src/hdl/cv32a65x_pf_types_pkg.sv`](../src/hdl/cv32a65x_pf_types_pkg.sv), [`src/hdl/cv32a65x_core_inst.sv`](../src/hdl/cv32a65x_core_inst.sv), [`src/hdl/cv32a65x_obi_to_axi4.sv`](../src/hdl/cv32a65x_obi_to_axi4.sv), [`src/hdl/cv32a65x_debug_module.sv`](../src/hdl/cv32a65x_debug_module.sv), and [`src/hdl/cv32a65x_pf_top.v`](../src/hdl/cv32a65x_pf_top.v)

The matrix and sections below summarize each technical consideration encountered during project import, design-hierarchy elaboration, synthesis, netlist hand-off, and multi-corner timing closure, along with the adaptation applied.

---

## Summary Matrix

| # | Flow Stage | Technical Consideration | Adaptation Applied | Key Files |
| :-: | :--- | :--- | :--- | :--- |
| **1** | HDL Import & Compile Order | Cross-package dependencies across 15 SystemVerilog packages and `.svh` headers | Concatenate all 15 packages in topological order into `000_cva6_pkgs.sv` and stage numbered RTL units (`001_..082_*.sv`) with ordered global include paths | `src/hdl_source.tcl` |
| **2** | Static Hierarchy Scan | Standalone module pre-elaboration at default `cva6_cfg_empty = '0` evaluates `0` widths or division by `0` | Provide non-zero structural defaults in `make_cva6_cfg_empty()` (under `` `ifndef SYNTHESIS ``), set `NrMaxPMPEntries = 8`, and clamp divisor/index `localparam`s to `>= 1` | `config_pkg.sv`, `btb.sv`, `trigger_module.sv`, `lzc.sv` |
| **3** | Static Hierarchy Graph | Recursive self-instantiation (`popcount` instantiating `popcount`) appears as a cycle during static graph traversal | Replace recursive tree instantiation with an equivalent combinational binary-accumulation `for` loop | `popcount.sv` |
| **4** | Front-End Range Checking | Inactive `generate` / `if` branches (RV64, FPU, RVH) still undergo constant bit-select bounds checks | Zero-extend into local 64-bit/`FLen`-padded helper vectors and index multi-port arrays via `[CVA6Cfg.Nr* - 1]` | `aes.sv`, `alu.sv`, `alu_wrapper.sv`, `amo_buffer.sv`, `commit_stage.sv`, `csr_regfile.sv`, `cva6_tlb.sv`, `cva6_shared_tlb.sv`, `ex_stage.sv`, `fpu_wrap.sv`, `issue_read_operands.sv` |
| **5** | Inter-Module Struct Ports | Nested `parameter type` / `localparam type` struct ports and 2-level member chains (`mem_q[i].sbe.field`) across hierarchy boundaries | Promote `cva6.sv` CV-X-IF types to `parameter type`, flatten internal `forwarding_t`, `sb_mem_t`, and `load_store_unit` struct ports into packed bit-vectors, and widen `cvxif_req_pad` (`[319:0]`) for `TRANS_ID_BITS = 3` (`257` bits) | `cva6.sv`, `cva6_pipeline.sv`, `issue_stage.sv`, `scoreboard.sv`, `issue_read_operands.sv`, `ex_stage.sv`, `load_store_unit.sv`, `cv32a65x_core_inst.sv` |
| **6** | SystemVerilog Subset Syntax | Streaming byte-swap `{<<8{...}}`, field assignment on implicit function return names, procedural `static`, and implicit port net types | Use explicit indexed byte-swap loops, local `res` return structs with `return res;`, automatic combinational variables, and explicit `logic` port types | `cva6_ptw.sv`, `load_unit.sv`, `store_unit.sv`, `frontend_fetch_phys.sv`, `frontend_fetch_vipt.sv`, `macro_decoder.sv`, `cva6_rvfi_probes.sv`, `cvxif_issue_register_commit_if_driver.sv` |
| **7** | Unused Subsystems & SVA | Unreferenced `hpdcache`/`fpnew`/`cva6_mmu` modules in disabled branches and simulation SVA (`assert property`, `$fatal`, `$urandom`) | Guard disabled subsystem instantiations with `CVA6_ENABLE_*` macros and enclose SVA / random `initial` blocks in `` `ifndef SYNTHESIS `` | `cva6.sv`, `fpu_wrap.sv`, `load_store_unit.sv`, `utils_macros.svh`, `ariane_regfile_fpga.sv`, `csr_regfile.sv`, `scoreboard.sv`, `pmp_entry.sv` |
| **8** | Post-Synth `.vm` & SmartDesign | Multi-kilobit `CVA6Cfg` module `localparam` serialized as an oversized netlist attribute; SmartDesign HDL+ requires Verilog-2001 ports | Host `CVA6Cfg` in package `cv32a65x_pf_types_pkg`, wrap `i_cva6` in zero-parameter `cv32a65x_core_inst`, and expose IEEE 1364-2001 `cv32a65x_pf_top.v` | `src/hdl/cv32a65x_pf_types_pkg.sv`, `cv32a65x_core_inst.sv`, `cv32a65x_pf_top.v` |
| **9** | Superscalar Widths & Timing | `FETCH_WIDTH = 64` over a 32-bit SoC AXI4 fabric, `X_NUM_RS = 2` vs. `NrRgprPorts = 4`, and 41-stage 8-entry PMP -> 8-entry dual-issue scoreboard path | 2-beat 32-bit AXI4 `INCR` burst instruction bridge (`ARLEN = 1`) + 64-bit DM ROM read, `.NrRgprPorts(CVA6Cfg.X_NUM_RS)` on `cvxif_example_coprocessor`, and `NrLoadPipeRegs = 1` / `NrStorePipeRegs = 1` | `cv32a65x_obi_to_axi4.sv`, `cv32a65x_debug_module.sv`, `cv32a65x_pf_subsys.sv`, `cv32a65x_pf_config_pkg.sv` |

---

## Detailed Walkthrough of Adaptations

### 1. Deterministic SystemVerilog Package & Module Ordering (`src/hdl_source.tcl`)
CVA6 defines types incrementally across 15 packages (`fpnew_pkg` → `cf_math_pkg` → `obi_pkg` → `config_pkg` → `cva6_config_pkg` → `riscv_pkg` → `axi_pkg` → `aes_pkg` → `triggers_pkg` → `ariane_pkg` → `wt_cache_pkg` → `instr_tracer_pkg` → `build_config_pkg` → `cvxif_instr_pkg` → `cv32a65x_pf_types_pkg`). Because automatic file-order discovery across multiple directories can compile consumer modules ahead of their package definitions, `src/hdl_source.tcl`:
- Bundles all 15 packages in strict dependency order into a single compilation unit (`build/hdl/000_cva6_pkgs.sv`).
- Copies the 82 required core and PULP common-cell modules with topological prefixes (`001_SyncDpRam.sv` .. `082_cva6.sv`) so every cold, warm, and GUI synthesis run elaborates in identical order.

### 2. Safe Pre-Elaboration Defaults & 8-Entry PMP Structural Bound (`config_pkg.sv`)
Upstream CVA6 sets `parameter config_pkg::cva6_cfg_t CVA6Cfg = config_pkg::cva6_cfg_empty` (all zeros) on internal modules to catch unconfigured instantiations in simulation. Before top-down parameter specialization propagates from the root module, static hierarchy scanners inspect each module at its default parameter values.
- Under `` `ifndef SYNTHESIS ``, `config_pkg.sv` initializes `cva6_cfg_empty` via `make_cva6_cfg_empty()` with valid minimal structural widths, while synthesis (`SYNTHESIS` defined) keeps `cva6_cfg_empty = '0` and receives the full `CVA6Cfg` constant from `cv32a65x_pf_types_pkg`.
- `NrMaxPMPEntries` in `config_pkg.sv` is set to `8` (matching `cv32a65x`'s `NrPMPEntries = 8`), trimming unused `pmpaddr8..63` / `pmpcfg2..15` storage wires while implementing all 8 architectural PMP entries (`pmpaddr0..7`, `pmpcfg0..1`).
- `btb.sv`, `trigger_module.sv`, and `lzc.sv` clamp derived local array bounds (`NR_ROWS`, `NR_TRIGGERS`, `K0`/`K1`) to `>= 1` so static range checks always succeed when a feature (`BTBEntries = 0`, `Sdtrig = 0`) is disabled.

### 3. Replacing Recursive Module Instantiation (`popcount.sv`)
`vendor/pulp-platform/common_cells/src/popcount.sv` recursively instantiates two half-width `popcount` children until `INPUT_WIDTH <= 2` (used by `Zbb` `CPOP`). Static hierarchy builders that construct the module dependency tree prior to evaluating `generate` stop conditions flag module self-instantiation as recursion. Replacing the recursive instances with a single combinational accumulation loop preserves identical `CPOP` behavior (verified across 407 `RV32B` hardware test vectors) while keeping the module hierarchy acyclic.

### 4. Constant Bit-Select Bounds in Disabled Configuration Branches
In shared `RV32`/`RV64` modules (`aes.sv`, `alu.sv`, `amo_buffer.sv`, `fpu_wrap.sv`, `cva6_tlb.sv`, `cva6_shared_tlb.sv`), SystemVerilog front-ends validate constant bit-selects inside `if (CVA6Cfg.IS_XLEN64)` blocks even when `XLEN = 32`. Introducing zero-padded local 64-bit vectors (`op_a64`, `operand_a_64`, `amo_rdata_pad`) satisfies compile-time bounds checking with zero hardware overhead (inactive branches still constant-fold away completely), while the dual-issue superscalar branches (`SuperscalarEn = 1`, `NrIssuePorts = 2`, `NrCommitPorts = 2`, `NrALUs = 2`) are active and fully synthesized in `cv32a65x`.

### 5. Flattening Nested `parameter type` Struct Ports & `TRANS_ID_BITS = 3` Padding
Passing nested `parameter type` structs across deep hierarchy boundaries (`issue_stage` ↔ `scoreboard` / `issue_read_operands`, and `ex_stage` ↔ `load_store_unit`), or writing two-level struct-member array updates (`mem_q[idx].sbe.field`) when `sbe` itself is a `parameter type`, can cause port-width or member-resolution mismatches between hierarchy scanning and synthesis:
- `cva6.sv` exposes its CV-X-IF types as standard `parameter type` entries (with their original macro defaults preserved).
- `scoreboard.sv` splits `sb_mem_t` into four parallel arrays (`mem_issued_q`, `mem_cancelled_q`, `mem_rd_fpr_q`, `mem_sbe_q`) and unpacks `forwarding_t` into its four constituent ports.
- `ex_stage.sv` and `load_store_unit.sv` pass packed bit-vectors of identical width across the `load_store_unit` boundary and unpack them locally into `ypb_*`, `fu_data_t`, and `exception_t` structs.
- Because `cv32a65x` increases `NrScoreboardEntries` from `4` to `8`, `TRANS_ID_BITS` widens from `2` to `3` bits, expanding `$bits(cvxif_req_t)` from `254` to `257` bits; `cv32a65x_core_inst.sv` and `cv32a65x_pf_subsys.sv` use `[319:0]` / `[191:0]` packed transport vectors to accommodate the wider transaction ID cleanly.

### 6. SystemVerilog-2012 Language Subset Refinements
To stay within portable IEEE 1800 synthesis constructs:
- **Streaming byte-reversal (`{<<8{...}}`):** Replaced in `cva6_ptw.sv`, `load_unit.sv`, and `store_unit.sv` with explicit byte-lane concatenation / `for` loops.
- **Struct return values in `function automatic`:** In `frontend_fetch_phys.sv` and `frontend_fetch_vipt.sv`, replaced partial member assignments on the implicit function-name variable (`add_access_fault.cause = ...`) with an explicit local `res` variable and `return res;`.
- **Combinational `static` & explicit port types:** Removed `static` on a combinational local variable in `macro_decoder.sv` and added `logic` keywords to vector ports in `cva6_rvfi_probes.sv`, `ex_stage.sv`, `issue_stage.sv`, and `cvxif_issue_register_commit_if_driver.sv`.

### 7. Optional Subsystem Guards & Simulation-Only Assertions
For the `cv32a65x` (`MEM_OBI`, M-mode + 8-entry PMP, integer + bit-manip) profile, `cva6_hpdcache_subsystem`, `fpnew_top`, and `cva6_mmu` are unused (`MemSubsystem == MEM_OBI`, `FpPresent == 0`, `MmuPresent == 0`). Guarding those inactive instantiations behind `CVA6_ENABLE_HPDCACHE`, `CVA6_ENABLE_FPU`, and `CVA6_ENABLE_MMU` avoids pulling unused cache and floating-point subtrees into the project, while `` `ifndef SYNTHESIS `` around `assert property`, `$fatal`, and `$urandom` initialization blocks keeps simulation checks intact for RTL verification.

### 8. Post-Synthesis Netlist Attribute Compactness & SmartDesign HDL+ Packaging
- **Package-Scoped `CVA6Cfg` (`src/hdl/cv32a65x_pf_types_pkg.sv` & `src/hdl/cv32a65x_core_inst.sv`):** Hosting `CVA6Cfg` inside `cv32a65x_pf_types_pkg` and instantiating `cva6` inside the zero-parameter `cv32a65x_core_inst` module prevents synthesis netlist writers from serializing a multi-kilobit `(* CVA6Cfg="..." *)` property string into the post-synthesis `.vm` netlist.
- **Verilog-2001 SmartDesign Outer Shell (`src/hdl/cv32a65x_pf_top.v`):** Provides pure IEEE 1364-2001 ports and integer/bit-vector parameters on the outer SmartDesign boundary so HDL+ Core creation and AMBA AXI4 Bus Interface (`M_AXI_INSTR`, `M_AXI_DATA`) mapping work natively on the SmartDesign canvas.

### 9. `cv32a65x`-Specific Superscalar, 64-Bit Fetch & Timing Closure Adaptations
- **64-Bit OBI Fetch to 2-Beat 32-Bit AXI4 `INCR` Burst (`cv32a65x_obi_to_axi4.sv` & `cv32a65x_debug_module.sv`):** Under `SuperscalarEn = 1`, CVA6 widens `FETCH_WIDTH` to `64` bits (`fetch_obi_req.a.addr` 8-byte aligned). Keeping the external SoC AXI4 fabric 32-bit preserves 100% peripheral/LSRAM compatibility with the `cv32e40x` and `cv32a60x` reference designs while `u_instr_obi_to_axi4` (`OBI_DATA_WIDTH = 64`, `READ_ONLY = 1`) issues 2-beat 32-bit AXI4 `INCR` bursts (`ARLEN = 8'd1`, `ARSIZE = 3'b010`) and reassembles `{beat1_rdata, beat0_rdata}` into a single 64-bit OBI fetch response (`obi_rvalid_o` driven strictly independent of `obi_rready_i` per OBI v1.5). The internal Debug Module (`0xF000_0000`) likewise serves 64-bit aligned instruction pairs (`{dm_mem_read(addr|4), dm_mem_read(addr&~7)}`) in 1 cycle and places a leading `FENCE.I` (`+0x900`) ahead of its dynamic Abstract Command / Program Buffer Micro-ROM so speculative BHT-predicted 64-bit fetches never execute stale command opcodes across back-to-back JTAG DMI commands.
- **Coprocessor Register Port Matching (`cv32a65x_pf_subsys.sv`):** Under `SuperscalarEn = 1`, CVA6's integer register file has `NrRgprPorts = 4` read ports (two issue slots × two operands), whereas `X_NUM_RS = 2` (`cvxif` operand struct `rs[1:0]`). Passing `.NrRgprPorts(CVA6Cfg.X_NUM_RS)` to `cvxif_example_coprocessor` ensures clean port-width alignment in `CPU_SYS_*_ORIG`.
- **FPGA LSU Pipeline Staging (`NrLoadPipeRegs = 1`, `NrStorePipeRegs = 1`):** Enabling 8 architectural PMP entries (`NrPMPEntries = 8`) places eight 34-bit `TOR`/range comparators (`i_pmp_data_if`) between LSU address generation and the 8-entry dual-issue speculative scoreboard (`41` logic levels at `NrLoadPipeRegs = 0`). Enabling CVA6's built-in FPGA LSU pipeline stages (`NrLoadPipeRegs = 1`, `NrStorePipeRegs = 1` in `cv32a65x_pf_config_pkg.sv`) breaks that combinational chain cleanly so `72.0 MHz` closes multi-corner post-layout timing with **`+1.308 ns` setup slack** ($F_{\max} = 80.35\text{ MHz}$, `12.446 ns` min period) and **`+0.103 ns` hold slack** (`0` violations across all corners).
