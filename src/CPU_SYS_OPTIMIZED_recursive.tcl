# Bottom-up hierarchical builder for CPU_SYS_OPTIMIZED

source hdl_source.tcl
if {![info exists ::_cv32a65x_hdl_just_loaded] || $::_cv32a65x_hdl_just_loaded} {
    build_design_hierarchy
}

source components/cv32a65x_axi4_to_apb3.tcl
source components/cv32a65x_fab_irq_lsram_periph.tcl
source components/cv32a65x_pf_top.tcl
if {![info exists ::_cv32a65x_hdl_just_loaded] || $::_cv32a65x_hdl_just_loaded} {
    build_design_hierarchy
}

source components/COREAPB3_C0.tcl
source components/COREAXI4INTERCONNECT_C0.tcl
source components/COREJTAGDEBUG_C0.tcl
source components/CORERESET_PF_C0.tcl
source components/PF_CCC_MPFS_FAST.tcl
source components/PF_SRAM_AHBL_AXI_C0.tcl
source components/PFSOC_INIT_MONITOR_C0.tcl
source components/PF_XCVR_REF_CLK_C0.tcl
source components/CPU_SYS_OPTIMIZED.tcl
build_design_hierarchy
