# Synplify Pro options for CVA6 (cv32a65x) SystemVerilog synthesis
set _syn_script_dir [file dirname [file normalize [info script]]]
set _syn_repo_root  [file dirname $_syn_script_dir]
set _syn_cva6_root  "$_syn_repo_root/ext_repos/cva6"

set _syn_inc_paths [join [list \
    "$_syn_script_dir/hdl" \
    "$_syn_cva6_root" \
    "$_syn_cva6_root/core/include" \
    "$_syn_cva6_root/core/cvfpu/src" \
    "$_syn_cva6_root/core/cvxif_example/include" \
    "$_syn_cva6_root/vendor/pulp-platform/obi/include" \
    "$_syn_cva6_root/vendor/pulp-platform/common_cells/include" \
    "$_syn_cva6_root/vendor/pulp-platform/axi/include" \
] ";"]

set_option -include_path $_syn_inc_paths
set_option -hdl_define -set "SYNTHESIS TARGET_SYNTHESIS"
set_option -frequency 72.000
