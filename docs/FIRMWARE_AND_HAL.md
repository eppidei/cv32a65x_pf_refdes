# Firmware, HAL & SoftConsole Guide

[Back to Main ReadMe](../ReadMe.md)

---

## 1. Portable Firmware Layout (`src/softconsole/`)

- **`src/softconsole/fw/` (`cv32a65x_hal` & Platform Compatibility Shim):**
  - `boards/cv32a65x_pf/fpga_design_config/fpga_design_config.h` — Default system clock (`SYS_CLK_FREQ = 72000000UL`), internal CLINT base (`0x0200_0000`), and APB peripheral base addresses (`0x7000_0000..0x7F00_0000`).
  - `cv32a65x_hal/cv32a65x_entry.S` — Reset entry (`_start` at `0x8000_0000`), **256-byte aligned 32-slot vectored trap table** (`__vector_table` at `0x8000_0100`, `.balign 256`, `.option norvc`), full caller/callee trap context save/restore, and `.sdata`/`.data`/`.bss` initialization.
  - `cv32a65x_hal/cv32a65x_regs.h` — CVA6 CSR & 8-entry PMP definitions (`pmpcfg0..1`, `pmpaddr0..7`), identification constants (`mvendorid = 0x0602`, `marchid = 0x03`, `misa = 0x4000_1106`), `Zihpm` event selectors (`CVA6_HPM_*` for loads, stores, branches, mispredicts, IF empty, and scoreboard stalls), and atomic 64-bit `mcycle` / `minstret` / `mhpmcounter3..8` readers.
  - `cv32a65x_hal/cv32a65x_hal.h` & `cv32a65x_hal.c` — Native `CV32A65X_*` CSR/CLINT/IRQ APIs plus full source-level `MRV_*` / `MRV32_*` aliases (`MRV_systick_config`, `MRV_read_mtime`, `MRV_raise_soft_irq`, `MRV_enable_local_irq`).
  - `cv32a65x_hal/cv32a65x_stubs.c` — Weak ISR hooks for `Exception_Handler`, `Software_IRQHandler` (`MSIP`), `SysTick_Handler` (`MTIP`), `External_IRQHandler` (`MEIP`), and `IRQ1_IRQHandler`.
  - `cv32a65x_hal/cv32a65x-ram.ld` & `cv32a65x-execute-in-place.ld` — Linker scripts targeting the `64 KB` AXI4 LSRAM (`0x8000_0000..0x8000_FFFF`), enforcing CVA6's 256-byte vectored `mtvec` alignment (`mtvec[7:1] == 0`), and reserving the top `512 B` for benchmark (`0x8000_FE00`) and self-test (`0x8000_FF00`) JTAG mailboxes.
  - `miv_rv32_hal/miv_rv32_hal.h` — Forwarding header allowing untouched `ext_repos/platform/hal` and `ext_repos/platform/drivers/fpga_ip/*` drivers to compile with **zero edits**.
- **`src/softconsole/cv32a65x-cpu-selftest/`:**
  - Portable Eclipse CDT project using `PROJECT_LOC`-relative linked folders (`src/fw` -> `../fw` and `src/platform` -> `../../../ext_repos/platform`).
  - `src/application/cv32a65x_isa_ext.h` — Toolchain-independent `.insn r`, `.insn i`, and `.2byte` inline assembly wrappers for all `32` `Zba`/`Zbb`/`Zbc`/`Zbs` bit-manipulation instructions, all `11` `Zcb` compressed instructions, and `9` `CV-X-IF` `custom-3` (`0x7B`) instructions so SoftConsole v2022.2's bundled GCC 8.3.0 (`-march=rv32imc -mabi=ilp32`) exercises every hardware extension in `cv32a65x`.
  - Build configurations:
    - **`cv32a65x-imcb-debug`**: `-march=rv32imc -mabi=ilp32 -O0 -g3` (benchmark kernels remain `-O2` via function attribute so performance telemetry stays representative during debug sessions).
    - **`cv32a65x-imcb-release`**: `-march=rv32imc -mabi=ilp32 -O2 -g -DNDEBUG`.

---

## 2. Headless CLI Compilation

Compile both Debug and Release `.elf` and `.hex` binaries without opening the SoftConsole GUI:

```powershell
.\build.bat ONLY_SC
```

Outputs are generated in:
- `src/softconsole/cv32a65x-cpu-selftest/cv32a65x-imcb-debug/cv32a65x-cpu-selftest.{elf,hex}`
- `src/softconsole/cv32a65x-cpu-selftest/cv32a65x-imcb-release/cv32a65x-cpu-selftest.{elf,hex}`

---

## 3. Opening & Debugging in SoftConsole v2022.2 GUI

- **Fastest (Ready-Made Workspace):** After running `.\build.bat` or `.\build.bat ONLY_SC`, launch **SoftConsole v2022.2** and point the workspace launcher directly to **`<repo_root>\sc_workspace`**. `cv32a65x-cpu-selftest` is already imported, indexed, and compiled—and your GUI breakpoints, window layout, and **Expressions** view are preserved across subsequent CLI builds.
- **Alternative (Import into Your Own Custom Workspace):**
  1. Open **SoftConsole v2022.2** with any workspace directory.
  2. Choose **File -> Import... -> General -> Existing Projects into Workspace** -> **Next**.
  3. Browse to `<repo_root>\src\softconsole\cv32a65x-cpu-selftest`, leave **"Copy projects into workspace" UNCHECKED**, and click **Finish**.

### Running on Hardware
1. Connect your programmed board via Embedded FlashPro / JTAG and launch **Run -> Debug Configurations... -> GDB OpenOCD Debugging -> `cv32a65x-cpu-selftest hw debug`**.
2. Click **Resume (F8)**, wait `~1 second` (`< 700 ms` total runtime), click **Suspend**, and inspect `g_selftest_report`, `g_fabric_test_report`, and `g_benchmark_report` in the **Expressions** view (or inspect the fixed mailboxes at `0x8000_FF00` and `0x8000_FE00`).
3. **Note on Locked PMP Entries (`Suite 14`):** Self-test Suite 14 verifies M-mode enforcement by setting `pmp7cfg.L = 1` (`TOR` read-only lock) on `g_pmp_guard_buf`. Per the RISC-V Privileged Specification, `L = 1` PMP entries remain locked until a hardware processor reset (`EXT_RST_N`, JTAG DMI `ndmreset`, or FPGA re-programming) pulses `core_rst_ni`. Assert board reset or DMI `ndmreset` before loading a different ELF binary layout into LSRAM.
4. **Zero-Halt Live Memory & MMIO Access (`SBA`):** Because `cv32a65x_debug_module` implements RISC-V Debug Spec v0.13.2 System Bus Access (`DMI 0x38..0x3C`, `SBCS = 0x2004_0407`) with a 16-cycle anti-starvation Data-OBI arbiter, OpenOCD (`riscv set_prefer_sba on`) and live debug GUIs can read/write LSRAM (`0x8000_0000`), APB3 peripherals (`0x7700_0000`), and CLINT (`0x0200_0000`) via `mdw/mww/mdh/mwh/mdb/mwb phys` or burst `array2mem ... phys` **while the dual-issue CPU remains running (`allrunning = 1`)**—even across tight `memcpy` loops—with `0` halts and `< 0.01%` CPU cycle overhead.
