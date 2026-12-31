# Ordered CVA6 (cv32a65x, MEM_OBI) RTL source manifest for Libero SoC / Synplify Pro
#
# Stages a single concatenated package bundle (000_cva6_pkgs.sv) followed by
# topologically numbered RTL modules (001_..082_*.sv) into build/cva6_staged/
# so every cold, warm, GUI, and SmartDesign hierarchy pass plus Synplify Pro
# netlist generation resolves SystemVerilog packages and parameterized modules
# in strict dependency order without `include "*.sv" duplicate discovery.

catch {project_settings -hdl {VERILOG} -verilog_mode {SYSTEM_VERILOG}}

set _src_root   [file normalize $::env(SOC_SRC_ROOT)]
set _repos_root [file normalize $::env(EXT_REPOS_ROOT)]
set _repo_root  [file dirname $_src_root]
set _cva6_root  "$_repos_root/cva6"
set _src_hdl    "$_src_root/hdl"
set _stage_dir  "$_repo_root/build/cva6_staged"
set _patch_file "$_src_root/patches/cva6_synplify.patch"

# Ensure nested core/cvfpu submodule is initialized for fpnew_pkg.sv
if {[file isdirectory "$_cva6_root/core"] && ![file isfile "$_cva6_root/core/cvfpu/src/fpnew_pkg.sv"]} {
    puts "INFO: Initializing nested CVA6 submodule core/cvfpu..."
    exec -ignorestderr -- git -C $_cva6_root submodule update --init core/cvfpu
}

# Ensure the tracked CVA6 Synplify compatibility patch is applied idempotently
if {[file isfile $_patch_file] && [file isdirectory "$_cva6_root/core"]} {
    if {[catch {exec git -C $_cva6_root apply --check -R $_patch_file 2>@1}]} {
        if {![catch {exec git -C $_cva6_root apply --check $_patch_file 2>@1}]} {
            puts "INFO: Applying CVA6 Synplify compatibility patch ($_patch_file)..."
            exec -ignorestderr -- git -C $_cva6_root apply $_patch_file
        } else {
            error "CVA6 submodule working tree neither matches clean base nor applied patch ($_patch_file)."
        }
    }
}

# Skip redundant re-staging when multiple *_recursive.tcl tops are loaded in one run
set ::_cv32a65x_hdl_just_loaded 0
if {[file exists "$_repo_root/build/hdl/000_cva6_pkgs.sv"] &&
    [info exists ::LiberoUtils::registeredBasenames] &&
    [dict exists $::LiberoUtils::registeredBasenames "hdl_import_dir|000_cva6_pkgs.sv"]} {
    return
}
set ::_cv32a65x_hdl_just_loaded 1

file delete -force $_stage_dir
file mkdir $_stage_dir

set_global_include_path_order -paths [list \
    "$_src_hdl" \
    "$_cva6_root/core/include" \
    "$_cva6_root/core/cvfpu/src" \
    "$_cva6_root/core/cvxif_example/include" \
    "$_cva6_root/vendor/pulp-platform/obi/include" \
    "$_cva6_root/vendor/pulp-platform/common_cells/include" \
    "$_cva6_root/vendor/pulp-platform/axi/include" \
]

# 1. Concatenate all 15 SystemVerilog packages in strict dependency order
set _cva6_pkg_files [list \
    "$_cva6_root/core/cvfpu/src/fpnew_pkg.sv" \
    "$_cva6_root/vendor/pulp-platform/common_cells/src/cf_math_pkg.sv" \
    "$_cva6_root/vendor/pulp-platform/obi/src/obi_pkg.sv" \
    "$_cva6_root/core/include/config_pkg.sv" \
    "$_src_hdl/cv32a65x_pf_config_pkg.sv" \
    "$_cva6_root/core/include/riscv_pkg.sv" \
    "$_cva6_root/vendor/pulp-platform/axi/src/axi_pkg.sv" \
    "$_cva6_root/core/include/aes_pkg.sv" \
    "$_cva6_root/core/include/triggers_pkg.sv" \
    "$_cva6_root/core/include/ariane_pkg.sv" \
    "$_cva6_root/core/include/wt_cache_pkg.sv" \
    "$_cva6_root/core/include/instr_tracer_pkg.sv" \
    "$_cva6_root/core/include/build_config_pkg.sv" \
    "$_cva6_root/core/cvxif_example/include/cvxif_instr_pkg.sv" \
    "$_src_hdl/cv32a65x_pf_types_pkg.sv" \
]

set _pkg_out [open "$_stage_dir/000_cva6_pkgs.sv" w]
fconfigure $_pkg_out -translation lf -encoding utf-8
puts $_pkg_out "// Auto-generated ordered SystemVerilog package bundle for CVA6 (cv32a65x)"
foreach _pf $_cva6_pkg_files {
    set _fin [open $_pf r]
    fconfigure $_fin -encoding utf-8
    set _txt [read $_fin]
    close $_fin
    puts $_pkg_out "\n// --- [file tail $_pf] ---"
    puts $_pkg_out $_txt
}
close $_pkg_out

# 2. Topologically ordered CVA6 RTL modules (FPGA RAMs, PULP cells, CV-X-IF, PMP, MMU, Frontend, Pipeline, OBI)
set _cva6_rtl_files [list \
    "$_cva6_root/vendor/pulp-platform/fpga-support/rtl/SyncDpRam.sv" \
    "$_cva6_root/vendor/pulp-platform/fpga-support/rtl/AsyncDpRam.sv" \
    "$_cva6_root/vendor/pulp-platform/fpga-support/rtl/AsyncThreePortRam.sv" \
    "$_cva6_root/vendor/pulp-platform/fpga-support/rtl/SyncThreePortRam.sv" \
    "$_cva6_root/vendor/pulp-platform/fpga-support/rtl/SyncDpRam_ind_r_w.sv" \
    "$_cva6_root/vendor/pulp-platform/tech_cells_generic/src/rtl/tc_sram.sv" \
    "$_cva6_root/common/local/util/tc_sram_wrapper.sv" \
    "$_cva6_root/common/local/util/sram.sv" \
    "$_cva6_root/vendor/pulp-platform/common_cells/src/fifo_v3.sv" \
    "$_cva6_root/vendor/pulp-platform/common_cells/src/lfsr.sv" \
    "$_cva6_root/vendor/pulp-platform/common_cells/src/lzc.sv" \
    "$_cva6_root/vendor/pulp-platform/common_cells/src/rr_arb_tree.sv" \
    "$_cva6_root/vendor/pulp-platform/common_cells/src/shift_reg.sv" \
    "$_cva6_root/vendor/pulp-platform/common_cells/src/popcount.sv" \
    "$_cva6_root/core/cva6_fifo_v3.sv" \
    "$_cva6_root/core/cvxif_compressed_if_driver.sv" \
    "$_cva6_root/core/cvxif_issue_register_commit_if_driver.sv" \
    "$_cva6_root/core/cvxif_fu.sv" \
    "$_cva6_root/core/cvxif_example/copro_alu.sv" \
    "$_cva6_root/core/cvxif_example/instr_decoder.sv" \
    "$_cva6_root/core/cvxif_example/compressed_instr_decoder.sv" \
    "$_cva6_root/core/cvxif_example/cvxif_example_coprocessor.sv" \
    "$_cva6_root/core/pmp/src/pmp_entry.sv" \
    "$_cva6_root/core/pmp/src/pmp.sv" \
    "$_cva6_root/core/pmp/src/pmp_data_if.sv" \
    "$_cva6_root/core/pmp/src/pmp_fetch_check.sv" \
    "$_cva6_root/core/cva6_mmu/cva6_tlb.sv" \
    "$_cva6_root/core/cva6_mmu/cva6_shared_tlb.sv" \
    "$_cva6_root/core/cva6_mmu/cva6_ptw.sv" \
    "$_cva6_root/core/cva6_mmu/cva6_mmu.sv" \
    "$_cva6_root/core/frontend/btb.sv" \
    "$_cva6_root/core/frontend/bht.sv" \
    "$_cva6_root/core/frontend/bht2lvl.sv" \
    "$_cva6_root/core/frontend/ras.sv" \
    "$_cva6_root/core/frontend/instr_scan.sv" \
    "$_cva6_root/core/frontend/instr_queue.sv" \
    "$_cva6_root/core/frontend/frontend_pcgen.sv" \
    "$_cva6_root/core/frontend/frontend_fetch_phys.sv" \
    "$_cva6_root/core/frontend/frontend_fetch_vipt.sv" \
    "$_cva6_root/core/frontend/frontend_bp_tables.sv" \
    "$_cva6_root/core/frontend/frontend_bp.sv" \
    "$_cva6_root/core/frontend/frontend_predictor.sv" \
    "$_cva6_root/core/frontend/frontend_dispatch.sv" \
    "$_cva6_root/core/frontend/frontend.sv" \
    "$_cva6_root/core/compressed_decoder.sv" \
    "$_cva6_root/core/custom_long_decoder.sv" \
    "$_cva6_root/core/macro_decoder.sv" \
    "$_cva6_root/core/zcmt_decoder.sv" \
    "$_cva6_root/core/decoder.sv" \
    "$_cva6_root/core/instr_realign.sv" \
    "$_cva6_root/core/id_stage.sv" \
    "$_cva6_root/core/ariane_regfile_ff.sv" \
    "$_cva6_root/core/ariane_regfile_fpga.sv" \
    "$_cva6_root/core/raw_checker.sv" \
    "$_cva6_root/core/scoreboard.sv" \
    "$_cva6_root/core/issue_read_operands.sv" \
    "$_cva6_root/core/issue_stage.sv" \
    "$_cva6_root/core/alu.sv" \
    "$_cva6_root/core/alu_wrapper.sv" \
    "$_cva6_root/core/aes.sv" \
    "$_cva6_root/core/fpu_wrap.sv" \
    "$_cva6_root/core/branch_unit.sv" \
    "$_cva6_root/core/csr_buffer.sv" \
    "$_cva6_root/core/multiplier.sv" \
    "$_cva6_root/core/serdiv.sv" \
    "$_cva6_root/core/mult.sv" \
    "$_cva6_root/core/load_unit.sv" \
    "$_cva6_root/core/store_buffer.sv" \
    "$_cva6_root/core/amo_buffer.sv" \
    "$_cva6_root/core/store_unit.sv" \
    "$_cva6_root/core/lsu_bypass.sv" \
    "$_cva6_root/core/load_store_unit.sv" \
    "$_cva6_root/core/ex_stage.sv" \
    "$_cva6_root/core/trigger_module.sv" \
    "$_cva6_root/core/csr_regfile.sv" \
    "$_cva6_root/core/controller.sv" \
    "$_cva6_root/core/perf_counters.sv" \
    "$_cva6_root/core/commit_stage.sv" \
    "$_cva6_root/core/cva6_rvfi_probes.sv" \
    "$_cva6_root/core/cva6_pipeline.sv" \
    "$_cva6_root/core/cache_subsystem/cva6_obi_adapter_subsystem.sv" \
    "$_cva6_root/core/cva6.sv" \
]

import_files -library work -hdl_source "$_stage_dir/000_cva6_pkgs.sv"
set _idx 1
foreach _rf $_cva6_rtl_files {
    set _num [format "%03d" $_idx]
    set _dst "$_stage_dir/${_num}_[file tail $_rf]"
    file copy -force $_rf $_dst
    import_files -library work -hdl_source $_dst
    incr _idx
}
file delete -force $_stage_dir

# 3. PolarFire CVA6 Subsystem RTL (linked from src/hdl)
create_links -library work -hdl_source "$_src_hdl/cv32a65x_obi_to_axi4.sv"
create_links -library work -hdl_source "$_src_hdl/cv32a65x_jtag_dtm.sv"
create_links -library work -hdl_source "$_src_hdl/cv32a65x_debug_module.sv"
create_links -library work -hdl_source "$_src_hdl/cv32a65x_clint.sv"
create_links -library work -hdl_source "$_src_hdl/cv32a65x_core_inst.sv"
create_links -library work -hdl_source "$_src_hdl/cv32a65x_pf_subsys.sv"

# 4. SmartDesign HDL+ Core Verilog-2001 Top Wrappers (imported into build/hdl/ for SPIRIT XML resolution)
import_files -library work -hdl_source "$_src_hdl/cv32a65x_axi4_to_apb3.v"
import_files -library work -hdl_source "$_src_hdl/cv32a65x_fab_irq_lsram_periph.v"
import_files -library work -hdl_source "$_src_hdl/cv32a65x_pf_top.v"
