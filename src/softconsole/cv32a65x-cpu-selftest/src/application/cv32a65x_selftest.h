/* Comprehensive 15-Suite Bare-Metal Architectural Self-Test for OpenHW CVA6
 * (cv32a65x) on PolarFire and PolarFire SoC FPGAs.
 *
 * Exercises:
 *   0. CSRs, CVA6 Identity, mcountinhibit, Zicntr & Zihpm Event Counters (3..8)
 *   1. Full RV32I ALU, Signed/Unsigned Compares, LUI/AUIPC & 0..31 Barrel Shifts
 *   2. Control Flow & Branch Predictor (BHT/BTB/RAS): All 6 Branches + JAL/JALR
 *   3. Scoreboard & Pipeline Hazards: RAW Forwarding, Load-Use, MUL/DIV & CSR
 *   4. AXI4 LSU & Store Buffer (NrStoreInFlight=2): Byte/Half/Word + Forwarding
 *   5. Zifencei: Runtime Code Generation in LSRAM & FENCE.I Frontend Sync
 *   6. RV32C + Zcb: All Compressed Quadrants, +2 Straddling Fetch & 11 Zcb Ops
 *   7. RV32M Multiplier Torture: 2,048 MUL/MULH/MULHSU/MULHU Ops vs RV32I Ref
 *   8. RV32M Serial Divider Torture: 2,048 DIV/DIVU/REM/REMU Ops vs RV32I Ref
 *   9. RV32B Bit-Manipulation: All 32 Zba + Zbb + Zbc + Zbs Instructions vs Ref
 *  10. CV-X-IF Coprocessor Interface: Runtime Probe + Stateless/Stateful/Long Ops
 *  11. Synchronous Exceptions & Precise mtval: ECALL, Illegal, Misaligned LD/ST
 *  12. Interrupt Controller: Priority (MEIP > MSIP > MTIP) & Direct/256B-Vector
 *  13. CLINT Dynamic Prescaler, 64-Bit MTIME/MTIMECMP & WFI Sleep/Wakeup
 *  14. 8-Entry Hardware PMP (G=1, TOR Lock Immutability & M-Mode R/W/X Faults)
 *
 * Inspect `g_selftest_report` in Expressions or read the mailbox at 0x8000_FF00.
 */
#ifndef CV32A65X_SELFTEST_H
#define CV32A65X_SELFTEST_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SELFTEST_MAGIC_RUNNING      0x11110001UL
#define SELFTEST_MAGIC_PASS         0xC0FFEE00UL
#define SELFTEST_MAGIC_FAIL_BASE    0xDEAD0000UL

/* 15 Architectural Self-Test Suite Bits (SELFTEST_ALL_MASK == 0x00007FFF) */
#define SELFTEST_BIT_CSR_HPM        (1UL << 0U)  /* 0x0001: CSRs, ID, Zicntr, Zihpm */
#define SELFTEST_BIT_RV32I_ALU      (1UL << 1U)  /* 0x0002: RV32I ALU, SLT/U, shifts */
#define SELFTEST_BIT_BRANCH_BP      (1UL << 2U)  /* 0x0004: 6 branches, JAL/R, BHT/RAS */
#define SELFTEST_BIT_SCOREBOARD_HZ  (1UL << 3U)  /* 0x0008: Scoreboard & load-use stalls */
#define SELFTEST_BIT_AXI_LSU_SB     (1UL << 4U)  /* 0x0010: AXI4 byte lanes & store buf */
#define SELFTEST_BIT_ZIFENCEI       (1UL << 5U)  /* 0x0020: Dynamic LSRAM code & fence.i */
#define SELFTEST_BIT_RV32C_ZCB      (1UL << 6U)  /* 0x0040: RVC + +2 straddle + 11 Zcb */
#define SELFTEST_BIT_RV32M_MULT     (1UL << 7U)  /* 0x0080: 2,048 MUL/MULH/HSU/HU checks */
#define SELFTEST_BIT_RV32M_DIV      (1UL << 8U)  /* 0x0100: 2,048 DIV/DIVU/REM/REMU */
#define SELFTEST_BIT_RV32B_BITMANIP (1UL << 9U)  /* 0x0200: 32 Zba/Zbb/Zbc/Zbs ops */
#define SELFTEST_BIT_CVXIF          (1UL << 10U) /* 0x0400: CV-X-IF probe & execution */
#define SELFTEST_BIT_EXC_MTVAL      (1UL << 11U) /* 0x0800: ECALL, Illegal, Misalign+mtval */
#define SELFTEST_BIT_IRQ_CTRL       (1UL << 12U) /* 0x1000: MEIP>MSIP>MTIP + Direct/Vec */
#define SELFTEST_BIT_CLINT_WFI      (1UL << 13U) /* 0x2000: Prescaler, MTIME & WFI wake */
#define SELFTEST_BIT_PMP_8ENTRY     (1UL << 14U) /* 0x4000: 8-Entry PMP CSRs & M-mode R/W/X */

#define SELFTEST_NUM_SUITES         15U
#define SELFTEST_ALL_MASK           0x00007FFFUL

/* Fixed LSRAM summary mailbox (top 256 bytes of 64 KB LSRAM @ 0x8000_FF00) */
#define SELFTEST_MAILBOX_ADDR       0x8000FF00UL

typedef struct
{
    uint32_t magic_status;          /* 0xC0FFEE00 = PASS, 0xDEADxxxx = FAIL */
    uint32_t overall_passed;        /* 1 if all 15 suites passed, 0 otherwise */
    uint32_t passed_mask;           /* Bitmask of suites passed (expect 0x7FFF) */
    uint32_t failed_mask;           /* Bitmask of suites failed (expect 0x0000) */
    uint32_t first_failure_code;    /* Detailed sub-test error code (0 = none) */

    /* Observed CVA6 (cv32a65x) identification & configuration CSRs */
    uint32_t misa_val;              /* Expect 0x40001106 (RV32 + IMCB) */
    uint32_t mvendorid_val;         /* Expect 0x00000602 (OpenHW Group) */
    uint32_t marchid_val;           /* Expect 0x00000003 (CVA6 / Ariane) */
    uint32_t mimpid_val;            /* Expect 0x00000000 */
    uint32_t mhartid_val;           /* Expect 0x00000000 */
    uint32_t mtvec_val;             /* Expect 0x80000101 (256B-aligned Vectored) */
    uint32_t boot_mtime_prescaler;  /* 72 on *_OPTIMIZED, 45 on *_ORIG */
    uint32_t cvxif_copro_detected;  /* 0 on *_OPTIMIZED, 1 on *_ORIG */

    /* Detailed architectural verification counters */
    uint32_t hpm_load_cnt;          /* Zihpm CVA6_HPM_LOAD_ACCESS verified */
    uint32_t hpm_store_cnt;         /* Zihpm CVA6_HPM_STORE_ACCESS verified */
    uint32_t hpm_branch_cnt;        /* Zihpm CVA6_HPM_BRANCH_INSTR verified */
    uint32_t hpm_mispredict_cnt;    /* Zihpm CVA6_HPM_BRANCH_MISPREDICT observed */
    uint32_t hpm_stall_cnt;         /* Zihpm CVA6_HPM_PIPELINE_STALL verified */
    uint32_t zcb_ops_verified;      /* 11 Zcb compressed ops verified */
    uint32_t zifencei_runs;         /* Dynamic code patches executed via fence.i */
    uint32_t mult_vectors_checked;  /* 2,048 MUL/MULH/MULHSU/MULHU ops verified */
    uint32_t div_vectors_checked;   /* 2,048 DIV/DIVU/REM/REMU ops verified */
    uint32_t bitmanip_ops_checked;  /* Zba/Zbb/Zbc/Zbs vector checks verified */
    uint32_t cvxif_ops_checked;     /* CV-X-IF coprocessor checks (0 or 12) */
    uint32_t ecall_trap_count;      /* Synchronous ECALL traps handled */
    uint32_t illegal_trap_count;    /* 16b/32b/CSR/CV-X-IF illegal traps handled */
    uint32_t misaligned_trap_count; /* Precise LD/ST misaligned traps + mtval */
    uint32_t soft_irq_count;        /* MSIP software interrupts handled */
    uint32_t systick_irq_count;     /* MTIP timer interrupts handled */
    uint32_t ext_irq_probe_count;   /* MEIP external interrupt priority probe */
    uint32_t irq_priority_order;    /* Expect 0xB37 (MEIP=11 > MSIP=3 > MTIP=7) */
    uint32_t direct_mode_traps;     /* Traps dispatched in mtvec Direct Mode (0) */
    uint32_t wfi_wakeup_count;      /* WFI sleep->wakeup cycles verified */
    uint32_t pmp_entries_verified;  /* Hardware PMP entries verified (expect 8) */
    uint32_t pmp_fault_count;       /* M-mode locked PMP store/exec faults verified */

    /* Timer & cycle readings */
    uint64_t mtime_end;             /* CLINT 64-bit MTIME reading */
    uint64_t total_cycles;          /* Total CPU clock cycles across all 15 suites */
    uint64_t total_instret;         /* Total instructions retired across 15 suites */
} cv32a65x_selftest_report_t;

extern volatile cv32a65x_selftest_report_t g_selftest_report;
extern volatile uint32_t g_boot_mtime_prescaler;

/* Shared ISR hooks for Suite 12 (MEIP priority probe) & Benchmark Kernel 6 */
extern volatile uint32_t g_selftest_ext_irq_probe;
extern volatile uint32_t g_bench_irq_probe_active;
extern volatile uint32_t g_bench_irq_hits;
extern volatile uint32_t g_bench_isr_entry_cy;
extern volatile uint32_t g_bench_isr_exit_cy;

void CV32A65X_selftest_on_ext_irq_probe(void);
uint32_t CV32A65X_probe_cvxif_coprocessor(void);
uint32_t CV32A65X_run_full_selftest(void);

#ifdef __cplusplus
}
#endif

#endif /* CV32A65X_SELFTEST_H */
