# Build Automation & Git Workflow

[Back to Main ReadMe](../ReadMe.md)

---

## 1. Turnkey CLI Build Commands

`build.bat` (Windows) and `build.sh` (Linux) auto-detect **Libero SoC** (matching `project.version_tested` in the selected `BuildCfg`) and **SoftConsole**, sync `ext_repos/` if missing, apply the tracked CVA6 synthesis patch idempotently, execute the Libero FPGA flow, and compile SoftConsole firmware headlessly:

```powershell
# Full FPGA + SoftConsole build using default src/BuildCfg.tcl (MPF300 Splash Kit, 72 MHz)
.\build.bat

# Build using a specific board / CV-X-IF coprocessor BuildCfg file in src/
.\build.bat cfg:BuildCfg_mpf300_splash_orig
.\build.bat cfg:BuildCfg_mpf300_video
.\build.bat cfg:BuildCfg_mpf300_video_orig
.\build.bat cfg:BuildCfg_mpfs250_video
.\build.bat cfg:BuildCfg_mpfs250_video_orig

# Create Libero project (with board *_OPTIMIZED & *_ORIG CPU_SYS* SmartDesigns loaded) + build SoftConsole only
.\build.bat SKIP_BUILD SKIP_PROG

# Headless SoftConsole firmware rebuild only
.\build.bat ONLY_SC
```

> **Optional environment overrides:** Set `LIBERO_EXE` (or `LIBERO_BIN`) and `SC_INSTALL_DIR` if your tools are installed in custom directories.

---

## 2. CLI Arguments & Partial-Flow Flags

| Argument / Flag | Description |
| :--- | :--- |
| `cfg:<BuildCfgName>` | Selects an alternate `BuildCfg` file in `src/` (with or without `.tcl`; aliases `config:` and `buildcfg:`). Defaults to `src/BuildCfg.tcl`. |
| `top:<ModuleName>` | Overrides `project.top_level` for the active run (e.g. `top:CPU_SYS_SPLASH_ORIG`). |
| `SKIP_PRJ` | Skips `new_project` and hierarchy creation—runs synthesis/P&R/prog on the existing `build/*.prjx`. |
| `SKIP_BUILD` | Skips `SYNTHESIZE`, `PLACEROUTE`, and `VERIFYTIMING`. |
| `SKIP_PROG` | Skips `GENERATEPROGRAMMINGDATA` and `GENERATEPROGRAMMINGFILE`. |
| `ONLY_SC` | Skips all Libero FPGA project/build/prog stages and runs headless SoftConsole compilation only. |
| `SKIP_SC` | Runs the Libero FPGA flow without running headless SoftConsole compilation. |
| `SKIP_EXT_REPOS` | Skips `ext_repos` git check/sync (useful for offline runs once `ext_repos/` is populated). |
| `UPDATE_EXT_REPOS` | Syncs `ext_repos/` submodules to the `commit` / `ref` configured in `BuildCfg`. |

---

## 3. Topological CVA6 RTL Staging & Tracked Patch (`src/hdl_source.tcl`)

During project creation, `src/hdl_source.tcl` performs two automated steps before importing HDL (see **[SystemVerilog Synthesis & Hierarchy Adaptations](SYNTHESIS_ADAPTATIONS.md)** for full technical details):

1. **Idempotent Patch Application (`src/patches/cva6_synplify.patch`):**
   - Checks `git -C ext_repos/cva6 apply --check -R src/patches/cva6_synplify.patch`. If the patch is already applied, nothing is modified; if `ext_repos/cva6` is at its clean upstream commit (for example right after `git submodule update`), `hdl_source.tcl` applies the patch automatically.
   - To revert `ext_repos/cva6` to a clean working tree at any time:
     ```powershell
     git -C ext_repos/cva6 checkout -- .
     ```
2. **Ordered SystemVerilog Package & Module Staging:**
   - Concatenates all 15 SystemVerilog packages (`fpnew_pkg`, `cf_math_pkg`, `obi_pkg`, `config_pkg`, `cv32a65x_pf_config_pkg`, `riscv_pkg`, `axi_pkg`, `aes_pkg`, `triggers_pkg`, `ariane_pkg`, `wt_cache_pkg`, `instr_tracer_pkg`, `build_config_pkg`, `cvxif_instr_pkg`, and `cv32a65x_pf_types_pkg`) into `build/hdl/000_cva6_pkgs.sv` followed by numbered core RTL files (`001_..082_*.sv`), while linking PolarFire subsystem wrappers (`src/hdl/*.sv`) via `create_links`.

---

## 4. Inspecting & Switching `CPU_SYS*` SmartDesigns in Libero GUI

Because Libero SoC locks the target FPGA die/package per `.prjx` project, `project.recursive_tops` in each `src/BuildCfg*.tcl` loads **only the two `*_OPTIMIZED` (`72 MHz`, `CVXIF_COPRO_EN = 0`) and `*_ORIG` (`45 MHz`, `CVXIF_COPRO_EN = 1`) SmartDesign variants belonging to the selected board**:
- **MPF300 Splash Kit** (`BuildCfg.tcl`, `BuildCfg_mpf300_splash*.tcl`): `CPU_SYS_SPLASH_OPTIMIZED` & `CPU_SYS_SPLASH_ORIG`
- **MPF300 Video Kit** (`BuildCfg_mpf300_video*.tcl`): `CPU_SYS_VIDEO_OPTIMIZED` & `CPU_SYS_VIDEO_ORIG`
- **MPFS250 SoC Video Kit** (`BuildCfg_mpfs250_video*.tcl`): `CPU_SYS_OPTIMIZED` & `CPU_SYS_ORIG`

1. Open `build/<project_name>.prjx` in **Libero SoC 2025.1**.
2. In **Design Hierarchy**, double-click either `CPU_SYS*_OPTIMIZED` or `CPU_SYS*_ORIG` to inspect or edit `PF_CCC_*` PLL clocking, `cv32a65x_pf_top` parameters (`CVXIF_COPRO_EN`, `CLINT_PRESCALER`, `INTERNAL_JTAG_DM`, `INTERNAL_CLINT`), or AXI4/APB3 peripherals.
3. To switch between `*_OPTIMIZED` and `*_ORIG` inside the open GUI project: right-click the desired SmartDesign -> **Set As Root**, then run **Manage Constraints -> Derive Constraints**. No extra Verilog macro definitions are required because `CVXIF_COPRO_EN` and `CLINT_PRESCALER` are parameterized directly on `cv32a65x_pf_top`.
4. To target a different evaluation board (different FPGA die/package), run `.\build.bat cfg:BuildCfg_<board>` from the CLI.

---

## 5. Pinned External Submodules (`ext_repos/`) & `scripts/` Subtree Maintenance

External repositories are managed as **Git submodules** (`mode "submodule"`) pinned to exact hardware-verified 40-character commit SHAs across `src/BuildCfg*.tcl`:

- **OpenHW CVA6 (`ext_repos/cva6`):** `https://github.com/openhwfoundation/cva6.git` @ `bc70d82da186048a64b95060fb22f388895a2909` *(including recursive PULP & `cvfpu` vendor submodules)*
- **Platform HAL/Drivers (`ext_repos/platform`):** `https://github.com/Mi-V-Soft-RISC-V/platform.git` @ `4f72a3df85bd8456cab07cbcb6e6eed63f4950e9`

```powershell
# Pull latest LiberoScript updates into scripts/
git subtree pull --prefix scripts C:/prj_new/LiberoScript main --squash

# Push local scripts/ improvements back to LiberoScript
git subtree push --prefix scripts C:/prj_new/LiberoScript main
```
