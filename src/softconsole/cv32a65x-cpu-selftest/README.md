# `cv32a65x-cpu-selftest` — Bare-Metal Self-Test, Fabric IRQ Suite & Benchmark

In-place importable SoftConsole v2022.2 CDT project verifying the **CVA6 (`cv32a65x`)** dual-issue superscalar PolarFire / PolarFire SoC reference design across all 6 `CPU_SYS*` hardware configurations (`72 MHz` Optimized and `45 MHz` Full `CV-X-IF`).

## Build Configurations

- **`cv32a65x-imcb-debug`** (`-march=rv32imc -mabi=ilp32 -O0 -g3`)
- **`cv32a65x-imcb-release`** (`-march=rv32imc -mabi=ilp32 -O2 -g -DNDEBUG`)

Build headlessly from the repository root via `.\build.bat ONLY_SC`, or open `<repo_root>\sc_workspace` directly in SoftConsole v2022.2.

## Live JTAG Verification Symbols

- `g_selftest_report` (`0x8000_FF00`) — Expect `magic_status == 0xC0FFEE00` (`passed_mask == 0x7FFF`, all 15 ISA/CSR/dual-issue scoreboard/8-entry PMP/trap suites).
- `g_fabric_test_report` — Expect `magic_status == 0xFAB10000` (`passed_mask == 0x3`, AXI4-to-APB3 + `RAM1K20` + 17-channel `MEIP` priority & 32-frame autonomous timer-to-LSRAM suite).
- `g_benchmark_report` (`0x8000_FE00`) — Expect `magic_status == 0xBE4C0000` (`combined_checksum == 0x64D4D6B9`, 6-kernel CPU/DSP/AXI4/IRQ benchmark + `Zihpm` telemetry).
