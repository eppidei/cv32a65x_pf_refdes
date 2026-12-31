/* Cross-Family & Cross-Core CPU, DSP/M-Extension, AXI4 Memory, Branch
 * Predictor & Interrupt Latency Benchmark Suite for OpenHW CVA6 (cv32a65x)
 * on PolarFire and PolarFire SoC FPGAs.
 *
 * Evaluates all 6 hardware configurations in the cv32a65x reference family:
 *   - MPF300 Splash Kit : CPU_SYS_SPLASH_OPTIMIZED (72 MHz, CVXIF_COPRO_EN=0)
 *                         CPU_SYS_SPLASH_ORIG      (45 MHz, CVXIF_COPRO_EN=1)
 *   - MPF300 Video Kit  : CPU_SYS_VIDEO_OPTIMIZED  (72 MHz, CVXIF_COPRO_EN=0)
 *                         CPU_SYS_VIDEO_ORIG       (45 MHz, CVXIF_COPRO_EN=1)
 *   - MPFS250 Video Kit : CPU_SYS_OPTIMIZED        (72 MHz, CVXIF_COPRO_EN=0)
 *                         CPU_SYS_ORIG             (45 MHz, CVXIF_COPRO_EN=1)
 *
 * Uses identical kernel workloads, operation counts, and composite score
 * formulas (arch_score_per_mhz & family_perf_score) to cv32e40x_benchmark so
 * CV32A65X and CV32E40X can be compared apples-to-apples on the same FPGA.
 *
 * Inspect `g_benchmark_report` in Expressions or read the mailbox at 0x8000_FE00.
 */
#ifndef CV32A65X_BENCHMARK_H
#define CV32A65X_BENCHMARK_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define BENCH_MAGIC_RUNNING             0x11110002UL
#define BENCH_MAGIC_PASS                0xBE4C0000UL
#define BENCH_MAGIC_FAIL_BASE           0xBADB0000UL

/* Detected hardware implementation flavour */
#define CV32A65X_FLAVOUR_ORIG_CVXIF     0UL /* 45 MHz: CVXIF_COPRO_EN = 1 */
#define CV32A65X_FLAVOUR_OPTIMIZED      1UL /* 72 MHz: CVXIF_COPRO_EN = 0 */

#define CV32A65X_FAMILY_FAST_CLK_HZ     72000000UL
#define CV32A65X_FAMILY_ORIG_CLK_HZ     45000000UL

/* Fixed LSRAM benchmark summary mailbox (256 B @ 0x8000_FE00..0x8000_FEFF) */
#define BENCHMARK_MAILBOX_ADDR          0x8000FE00UL

typedef struct
{
    uint32_t work_ops;          /* Logical kernel operations completed */
    uint32_t cycles;            /* Exact CPU clock cycles (mcycle) */
    uint32_t instret;           /* Exact instructions retired (minstret) */
    uint32_t ipc_x1000;         /* Instructions Per Cycle x 1000 (1000 = 1.000 IPC) */
    uint32_t cpi_x1000;         /* Cycles Per Instruction x 1000 (1000 = 1.000 CPI) */
    uint32_t elapsed_us;        /* Wall-clock time in microseconds at effective_clk_hz */
    uint32_t kops_per_sec;      /* Wall-clock throughput (1,000 ops/s at effective_clk_hz) */
    uint32_t ops_per_mhz;       /* Clock-independent efficiency (ops/s per MHz) */
    uint32_t checksum;          /* Deterministic self-verification checksum */
} cv32a65x_bench_kernel_t;

typedef struct
{
    uint32_t magic_status;              /* 0xBE4C0000 = PASS, 0xBADBxxxx = FAIL */
    uint32_t benchmark_passed;          /* 1 if all 6 kernels verified, 0 on error */
    uint32_t failure_code;              /* 0 = none, else failing kernel ID */

    /* Auto-detected hardware flavour, clock & execution latencies */
    uint32_t detected_hw_flavour;       /* 1 = Optimized (72 MHz), 0 = Orig CV-X-IF (45 MHz) */
    uint32_t cvxif_present;             /* 1 if CV-X-IF custom-3 coprocessor active */
    uint32_t effective_clk_hz;          /* Clock used for wall-clock metrics (Hz) */
    uint32_t effective_clk_mhz;         /* Clock used for wall-clock metrics (MHz) */
    uint32_t mul_latency_x10;           /* Measured dependent MUL cycles x 10 */
    uint32_t mulh_latency_x10;          /* Measured dependent MULH cycles x 10 */
    uint32_t divu_avg_latency_x10;      /* Measured average DIVU cycles x 10 */

    /* Overall cross-family & cross-core composite benchmark summary */
    uint32_t family_perf_score;         /* Wall-clock composite score (higher = faster HW) */
    uint32_t arch_score_per_mhz;        /* Clock-normalized score/MHz (pure IPC efficiency) */
    uint32_t overall_ipc_x1000;         /* Aggregate Instructions Per Cycle x 1000 */
    uint32_t overall_cpi_x1000;         /* Aggregate Cycles Per Instruction x 1000 */
    uint32_t total_elapsed_us;          /* Total wall-clock benchmark duration (us) */
    uint64_t total_cycles;              /* Total CPU clock cycles across kernels 1..6 */
    uint64_t total_instret;             /* Total instructions retired across kernels 1..6 */
    uint64_t clint_1to1_cycles;         /* CLINT MTIME (prescaler=1) cycle cross-check */
    uint32_t combined_checksum;         /* XOR/rotate fold of all 6 kernel checksums */

    /* CVA6 Hardware Microarchitectural Zihpm Telemetry Across Kernels 1..6 */
    uint32_t hpm_total_loads;           /* CVA6_HPM_LOAD_ACCESS across benchmark */
    uint32_t hpm_total_stores;          /* CVA6_HPM_STORE_ACCESS across benchmark */
    uint32_t hpm_total_branches;        /* CVA6_HPM_BRANCH_INSTR across benchmark */
    uint32_t hpm_branch_mispredicts;    /* CVA6_HPM_BRANCH_MISPREDICT across benchmark */
    uint32_t branch_accuracy_x10;       /* Branch prediction accuracy % x 10 (e.g. 965 = 96.5%) */
    uint32_t hpm_pipeline_stalls;       /* CVA6_HPM_PIPELINE_STALL across benchmark */

    /* 6 Workload Kernels (apples-to-apples with CV32E40X benchmark) */
    cv32a65x_bench_kernel_t k1_alu_ctrl;     /* Pure RV32IC: linked-list + FSM + sort */
    cv32a65x_bench_kernel_t k2_int32_matmul; /* MUL-heavy  : 8x8 int32 matrix multiply */
    cv32a65x_bench_kernel_t k3_dsp_q31_fir;  /* MULH-heavy : 32-tap Q1.31 DSP FIR filter */
    cv32a65x_bench_kernel_t k4_div_radix_gcd;/* DIV/REM    : Euclidean GCD + base-10 radix */
    cv32a65x_bench_kernel_t k5_axi_mem_crc;  /* AXI4 LSU   : LSRAM read/write/copy + CRC32 */
    cv32a65x_bench_kernel_t k6_irq_latency;  /* CLINT IRQ  : Vectored MSIP trap round-trip */

    /* Detailed AXI4 LSRAM Memory Subsystem Metrics (from Kernel 5) */
    uint32_t axi_read_cyc_per_word_x100;  /* Cycles per 32-bit LSRAM load x 100 */
    uint32_t axi_write_cyc_per_word_x100; /* Cycles per 32-bit LSRAM store x 100 */
    uint32_t axi_read_mbps;               /* Sequential 32-bit read bandwidth (MB/s) */
    uint32_t axi_write_mbps;              /* Sequential 32-bit write bandwidth (MB/s) */
    uint32_t axi_copy_mbps;               /* Sequential 32-bit memcpy bandwidth (MB/s) */

    /* Detailed Hardware Interrupt Latency Metrics (from Kernel 6) */
    uint32_t irq_entry_cycles;            /* Cycles from MSIP=1 store to ISR first insn */
    uint32_t irq_exit_cycles;             /* Cycles from ISR return through mret */
    uint32_t irq_roundtrip_cycles;        /* Total cycles per vectored IRQ round-trip */
    uint32_t irq_roundtrip_ns;            /* Total IRQ round-trip time in ns @ clk */
    uint32_t hpm_intr_taken_cnt;          /* Zihpm CVA6_HPM_EXCEPTION trap count */
} cv32a65x_benchmark_report_t;

extern volatile cv32a65x_benchmark_report_t g_benchmark_report;

uint32_t CV32A65X_run_benchmark(void);

#ifdef __cplusplus
}
#endif

#endif /* CV32A65X_BENCHMARK_H */
