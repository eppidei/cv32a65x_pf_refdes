# ==============================================================================
# Libero SoC Build Configuration
# Target      : MPF300 Splash Kit - Full CV-X-IF Coprocessor Flavour (45 MHz)
# Top Module  : CPU_SYS_SPLASH_ORIG
# Device      : PolarFire MPF300T-1FCG484 (EXT) @ 1.05V
# Usage       : .\build.bat cfg:BuildCfg_mpf300_splash_orig
#
# SYNTAX RULES:
#   1. Place '#' comments on their own line (no inline '#' comments).
#   2. Always use forward slashes '/' in paths inside quotes.
# ==============================================================================

logging {
    debug            0
    logfile          "./BuildLog.txt"
    debug_to_console 0
    trace_procs      1
}

environment {
    persist_os 1
    vars {
        {name "SOC_SRC_ROOT"   value "../src"}
        {name "EXT_REPOS_ROOT" value "../ext_repos"}
    }
}

project {
    name            "cv32a65x_mpf300_splash_orig"
    top_level       "CPU_SYS_SPLASH_ORIG"
    only_active_top 0
    recursive_tops  {"CPU_SYS_SPLASH_OPTIMIZED" "CPU_SYS_SPLASH_ORIG"}
    vault_location  ""
    version_tested  "2025.1"
}

device {
    family                  "PolarFire"
    die                     "MPF300T"
    package                 "FCG484"
    speed                   "-1"
    part_range              "EXT"
    voltage                 "1.05"
    io_default_std          "LVCMOS 1.8V"
    pll_supply              ""
    vdd_ramp_time           ""
    restrict_location_pins  1
    reserve_migration_pins  1
    restrict_probe_pins     0
    restrict_spi_pins       0
    sys_ctrl_suspend_mode   0
}

constraints {
    mode      "link"
    derive    1
    io        { "io_mpf300_splash_kit.pdc" }
    floorplan {}
    fdc       {}
    ndc       {}
    timing    {
        {file "cv32a65x_jtag_cdc.sdc" tools {S P V}}
    }
}

soc {
    mss_cfg ""
    hss_tag ""
}

ext_repos {
    base_dir     "ext_repos"
    default_mode "submodule"
    repos {
        {
            name   "cva6"
            url    "https://github.com/openhwfoundation/cva6.git"
            ref    "main"
            commit "bc70d82da186048a64b95060fb22f388895a2909"
            mode   "submodule"
            squash 1
        }
        {
            name   "platform"
            url    "https://github.com/Mi-V-Soft-RISC-V/platform.git"
            ref    "main"
            commit "4f72a3df85bd8456cab07cbcb6e6eed63f4950e9"
            mode   "submodule"
            squash 1
        }
    }
}

softconsole {
    enable      1
    install_dir ""
    run_stage   "post_flow"
    projects {
        {
            path      "cv32a65x-cpu-selftest"
            configs   {"cv32a65x-imcb-debug" "cv32a65x-imcb-release"}
            clean     1
            artifacts {}
        }
    }
}

tools {
    synthesize {
        auto_compile_point "false"
        synplify_options   ""
    }

    placeroute {
        timing_driven    "true"
        repair_min_delay "true"
    }
}

flow {
    commands {
        SYNTHESIZE
        PLACEROUTE
        VERIFYTIMING
        GENERATEPROGRAMMINGDATA
        GENERATEPROGRAMMINGFILE
    }
}
