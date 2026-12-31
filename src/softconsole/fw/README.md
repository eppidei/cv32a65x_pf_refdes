# `cv32a65x_hal` — Bare-Metal HAL & Platform Compatibility Layer

Portable bare-metal Hardware Abstraction Layer for the [OpenHW Foundation](https://github.com/openhwfoundation) **CVA6 (`cv32a65x`)** dual-issue superscalar processor subsystem (`cv32a65x_pf_top`) on PolarFire and PolarFire SoC FPGAs.

## Contents

- `boards/cv32a65x_pf/fpga_design_config/fpga_design_config.h` — Default `SYS_CLK_FREQ` (`72 MHz`), internal CLINT base (`0x0200_0000`), and APB peripheral slot addresses.
- `cv32a65x_hal/`
  - `cv32a65x-ram.ld` & `cv32a65x-execute-in-place.ld` — Linker scripts targeting the `64 KB` AXI4 LSRAM (`0x8000_0000..0x8000_FFFF`) with **256-byte aligned `.vectors`** (`ALIGN(0x100)`) and reserved `0x8000_FE00` / `0x8000_FF00` mailboxes.
  - `cv32a65x_entry.S` — Reset startup (`_start`), 32-slot `.option norvc` vectored trap table (`__vector_table`), trap context save/restore, and C runtime initialization.
  - `cv32a65x_regs.h`, `cv32a65x_hal.h`, `cv32a65x_hal.c` — CVA6 CSR & 8-entry PMP helpers, 64-bit CLINT timer/MSIP drivers, `Zihpm` performance counter helpers (`CVA6_HPM_*`), and `MRV_*` compatibility aliases.
  - `cv32a65x_stubs.c`, `cv32a65x_init.c`, `cv32a65x_syscall.c`, `cv32a65x_assert.h` — Weak interrupt handlers and `newlib-nano` syscalls.
- `miv_rv32_hal/miv_rv32_hal.h` — Drop-in forwarding header enabling unmodified `ext_repos/platform` drivers to compile directly against `cv32a65x_hal`.
