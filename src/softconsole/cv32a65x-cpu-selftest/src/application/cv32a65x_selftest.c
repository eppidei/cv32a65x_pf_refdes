/* Implementation of the Comprehensive 15-Suite OpenHW CVA6 (cv32a65x)
 * Bare-Metal Architectural CPU Self-Test for PolarFire and PolarFire SoC FPGAs.
 */
#pragma GCC optimize ("Og")

#include "cv32a65x_selftest.h"
#include "cv32a65x_isa_ext.h"
#include "cv32a65x_fabric_periph_test.h"
#include "hal/hal.h"
#include "cv32a65x_hal/cv32a65x_hal.h"

volatile cv32a65x_selftest_report_t g_selftest_report;
volatile uint32_t g_boot_mtime_prescaler = 72U;

/* Shared ISR hooks for Suite 12 MEIP probe and Benchmark Kernel 6 */
volatile uint32_t g_selftest_ext_irq_probe = 0U;
volatile uint32_t g_bench_irq_probe_active = 0U;
volatile uint32_t g_bench_irq_hits         = 0U;
volatile uint32_t g_bench_isr_entry_cy     = 0U;
volatile uint32_t g_bench_isr_exit_cy      = 0U;

/* Trap & ISR verification state */
static volatile uint32_t  g_expect_ecall       = 0U;
static volatile uint32_t  g_expect_illegal     = 0U;
static volatile uint32_t  g_expect_misaligned  = 0U;
static volatile uint32_t  g_expect_access_flt  = 0U;
static volatile uint32_t  g_expect_pmp_exec    = 0U;
static volatile uintptr_t g_pmp_exec_resume_pc = 0U;
static volatile uint32_t  g_access_fault_count = 0U;
static volatile uint32_t  g_ecall_count        = 0U;
static volatile uint32_t  g_illegal_count      = 0U;
static volatile uint32_t  g_misaligned_count   = 0U;
static volatile uint32_t  g_last_exc_cause     = 0U;
static volatile uintptr_t g_last_exc_tval      = 0U;
static volatile uint32_t  g_last_illegal_len   = 0U;
static volatile uint32_t  g_soft_irq_hits      = 0U;
static volatile uint32_t  g_systick_irq_hits   = 0U;
static volatile uint32_t  g_ext_irq_probe_hits = 0U;
static volatile uint32_t  g_record_irq_order   = 0U;
static volatile uint32_t  g_irq_order_log      = 0U;

static volatile uint8_t  __attribute__((aligned(16))) g_lsu_buf[64];
static volatile uint32_t __attribute__((aligned(16))) g_jit_buf[4];
static volatile uint32_t __attribute__((aligned(16))) g_pmp_guard_buf[4];

#define FAB_PERIPH_REG(off) (*(volatile uint32_t *)(CV32A65X_FAB_PERIPH_BASE_ADDR + (off)))

/* ============================================================================
 * Trap & Interrupt Handlers Overriding Weak Stubs in cv32a65x_stubs.c
 * ========================================================================== */
uintptr_t Exception_Handler(uintptr_t mcause, uintptr_t mepc, uintptr_t mtval)
{
    if ((g_expect_pmp_exec != 0U) && (mcause == EXC_INSTR_ACCESS_FAULT)) {
        g_last_exc_cause = (uint32_t)mcause;
        g_last_exc_tval  = mtval;
        g_access_fault_count++;
        return g_pmp_exec_resume_pc;
    }

    uint16_t parcel0  = *(const volatile uint16_t *)mepc;
    uint32_t insn_len = ((parcel0 & 0x0003U) == 0x0003U) ? 4U : 2U;

    if ((g_expect_access_flt != 0U) &&
        ((mcause == EXC_LOAD_ACCESS_FAULT) || (mcause == EXC_STORE_ACCESS_FAULT))) {
        g_last_exc_cause = (uint32_t)mcause;
        g_last_exc_tval  = mtval;
        g_access_fault_count++;
        return mepc + (uintptr_t)insn_len;
    }

    if ((g_expect_ecall != 0U) && (mcause == EXC_ECALL_FROM_M)) {
        g_last_exc_cause = (uint32_t)mcause;
        g_last_exc_tval  = mtval;
        g_ecall_count++;
        return mepc + 4U;
    }

    if ((g_expect_illegal != 0U) && (mcause == EXC_ILLEGAL_INSTR)) {
        g_last_exc_cause   = (uint32_t)mcause;
        g_last_exc_tval    = mtval;
        g_last_illegal_len = insn_len;
        g_illegal_count++;
        return mepc + (uintptr_t)insn_len;
    }

    if ((g_expect_misaligned != 0U) &&
        ((mcause == EXC_LOAD_MISALIGNED) || (mcause == EXC_STORE_MISALIGNED))) {
        g_last_exc_cause = (uint32_t)mcause;
        g_last_exc_tval  = mtval;
        g_misaligned_count++;
        return mepc + (uintptr_t)insn_len;
    }

    if (mcause == 3UL) {
        /* Breakpoint trap with dcsr.ebreakm == 0: spin safely without recursive ebreak */
        while (1) {}
    }

    g_selftest_report.first_failure_code = 0xEE00UL | ((uint32_t)mcause & 0xFFUL);
    g_selftest_report.magic_status = SELFTEST_MAGIC_FAIL_BASE | 0xFFUL;
    __asm__ volatile ("ebreak");
    while (1) {}
    return mepc;
}

void Software_IRQHandler(void)
{
    uint32_t entry_cy = (uint32_t)read_csr(mcycle);
    if (g_bench_irq_probe_active != 0U) {
        g_bench_isr_entry_cy = entry_cy;
        g_bench_irq_hits++;
        g_bench_isr_exit_cy  = (uint32_t)read_csr(mcycle);
        return;
    }

    g_soft_irq_hits++;
    if (g_record_irq_order != 0U) {
        g_irq_order_log = (g_irq_order_log << 4U) | 0x3UL;
    }
}

void SysTick_Handler(void)
{
    g_systick_irq_hits++;
    if (g_record_irq_order != 0U) {
        g_irq_order_log = (g_irq_order_log << 4U) | 0x7UL;
    }
}

void CV32A65X_selftest_on_ext_irq_probe(void)
{
    g_ext_irq_probe_hits++;
    if (g_record_irq_order != 0U) {
        g_irq_order_log = (g_irq_order_log << 4U) | 0xBUL;
    }
    FAB_PERIPH_REG(FAB_REG_IRQ_CLEAR)  = 0x0001FFFFUL;
    FAB_PERIPH_REG(FAB_REG_IRQ_ENABLE) = 0U;
}

/* ============================================================================
 * Pure RV32I Software Reference Models (Zero M/B Extensions Used)
 * ========================================================================== */
static uint64_t __attribute__((optimize("O0"), noinline))
sw_umul32x32(uint32_t a, uint32_t b)
{
    uint64_t acc  = 0ULL;
    uint64_t mcnd = (uint64_t)a;
    uint32_t mplr = b;

    for (uint32_t i = 0U; i < 32U; i++) {
        __asm__ volatile ("" : "+r"(mplr));
        if ((mplr & 1U) != 0U) {
            acc += mcnd;
        }
        mcnd <<= 1U;
        mplr >>= 1U;
    }
    return acc;
}

static uint32_t sw_ref_mul(uint32_t a, uint32_t b)
{
    return (uint32_t)(sw_umul32x32(a, b) & 0xFFFFFFFFULL);
}

static uint32_t sw_ref_mulhu(uint32_t a, uint32_t b)
{
    return (uint32_t)(sw_umul32x32(a, b) >> 32U);
}

static uint32_t sw_ref_mulh(uint32_t a, uint32_t b)
{
    int neg_a = ((a & 0x80000000UL) != 0UL);
    int neg_b = ((b & 0x80000000UL) != 0UL);
    uint32_t abs_a = neg_a ? (0U - a) : a;
    uint32_t abs_b = neg_b ? (0U - b) : b;
    uint64_t mag   = sw_umul32x32(abs_a, abs_b);
    if (neg_a ^ neg_b) {
        mag = 0ULL - mag;
    }
    return (uint32_t)(mag >> 32U);
}

static uint32_t sw_ref_mulhsu(uint32_t a, uint32_t b)
{
    int neg_a = ((a & 0x80000000UL) != 0UL);
    uint32_t abs_a = neg_a ? (0U - a) : a;
    uint64_t mag   = sw_umul32x32(abs_a, b);
    if (neg_a) {
        mag = 0ULL - mag;
    }
    return (uint32_t)(mag >> 32U);
}

static void __attribute__((optimize("O0"), noinline))
sw_udivrem32(uint32_t n, uint32_t d, uint32_t *q_out, uint32_t *r_out)
{
    if (d == 0U) {
        *q_out = 0xFFFFFFFFUL;
        *r_out = n;
        return;
    }
    uint32_t q = 0U;
    uint64_t r = 0ULL;
    for (int i = 31; i >= 0; i--) {
        __asm__ volatile ("" : "+r"(q));
        r = (r << 1U) | ((uint64_t)((n >> (uint32_t)i) & 1U));
        if (r >= (uint64_t)d) {
            r -= (uint64_t)d;
            q |= (1UL << (uint32_t)i);
        }
    }
    *q_out = q;
    *r_out = (uint32_t)r;
}

static void sw_sdivrem32(uint32_t n, uint32_t d, uint32_t *q_out, uint32_t *r_out)
{
    if (d == 0U) {
        *q_out = 0xFFFFFFFFUL;
        *r_out = n;
        return;
    }
    if ((n == 0x80000000UL) && (d == 0xFFFFFFFFUL)) {
        *q_out = 0x80000000UL;
        *r_out = 0U;
        return;
    }
    int neg_n = ((n & 0x80000000UL) != 0UL);
    int neg_d = ((d & 0x80000000UL) != 0UL);
    uint32_t abs_n = neg_n ? (0U - n) : n;
    uint32_t abs_d = neg_d ? (0U - d) : d;
    uint32_t uq = 0U, ur = 0U;
    sw_udivrem32(abs_n, abs_d, &uq, &ur);
    *q_out = (neg_n ^ neg_d) ? (0U - uq) : uq;
    *r_out = neg_n ? (0U - ur) : ur;
}

static inline uint32_t prng_next(uint32_t *state)
{
    uint32_t x = *state;
    x ^= (x << 13U);
    x ^= (x >> 17U);
    x ^= (x << 5U);
    *state = x;
    return x;
}

static inline uint32_t hw_mul(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("mul %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static inline uint32_t hw_mulh(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("mulh %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static inline uint32_t hw_mulhsu(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("mulhsu %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static inline uint32_t hw_mulhu(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("mulhu %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static inline uint32_t hw_div(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("div %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static inline uint32_t hw_divu(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("divu %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static inline uint32_t hw_rem(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("rem %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static inline uint32_t hw_remu(uint32_t a, uint32_t b)
{
    uint32_t r;
    __asm__ volatile ("remu %0, %1, %2" : "=r"(r) : "r"(a), "r"(b));
    return r;
}

static const uint32_t g_corner_operands[16] = {
    0x00000000UL,
    0x00000001UL,
    0x00000002UL,
    0x0001FFFFUL,
    0x00020000UL,
    0x0003FFFFUL,
    0x55555555UL,
    0x7FFF0001UL,
    0x7FFFFFFFUL,
    0x80000000UL,
    0x80000001UL,
    0xAAAAAAAAUL,
    0xFFFE0000UL,
    0xFFFE0001UL,
    0xFFFFFFFFUL,
    0x9ABCDEF1UL
};

/* ============================================================================
 * Suite 0 (0x0001): CSRs, CVA6 Identity, mcountinhibit, Zicntr & Zihpm (3..6)
 * ========================================================================== */
static uint32_t test_csr_id_and_hpm(void)
{
    uint32_t misa_v      = (uint32_t)read_csr(misa);
    uint32_t mvendorid_v = (uint32_t)read_csr(mvendorid);
    uint32_t marchid_v   = (uint32_t)read_csr(marchid);
    uint32_t mimpid_v    = (uint32_t)read_csr(mimpid);
    uint32_t mhartid_v   = (uint32_t)read_csr(mhartid);
    uint32_t mtvec_v     = (uint32_t)read_csr(mtvec);

    g_selftest_report.misa_val             = misa_v;
    g_selftest_report.mvendorid_val        = mvendorid_v;
    g_selftest_report.marchid_val          = marchid_v;
    g_selftest_report.mimpid_val           = mimpid_v;
    g_selftest_report.mhartid_val          = mhartid_v;
    g_selftest_report.mtvec_val            = mtvec_v;
    g_selftest_report.boot_mtime_prescaler = g_boot_mtime_prescaler;

    /* Expect MXL=1 (RV32) + I + M + C + B */
    if ((misa_v & CVA6_MISA_EXPECTED) != CVA6_MISA_EXPECTED) {
        return 0x0101UL;
    }
    /* OpenHW CVA6 mvendorid == 0x0602, marchid == 3, mhartid == 0 */
    if ((mvendorid_v != CVA6_MVENDORID_EXPECTED) ||
        (marchid_v != CVA6_MARCHID_EXPECTED)     ||
        (mhartid_v != 0UL)) {
        return 0x0102UL;
    }
    /* Verify mtvec is 256-byte aligned and in Vectored Mode (bits [7:0] == 0x01) */
    if ((mtvec_v & 0xFFUL) != 0x01UL) {
        return 0x0103UL;
    }

    /* Exercise all 6 CSR instruction encodings on mscratch */
    write_csr(mscratch, 0xA5A50000UL);
    uint32_t prev = (uint32_t)swap_csr(mscratch, 0x12340000UL);
    if (prev != 0xA5A50000UL) {
        return 0x0104UL;
    }
    (void)set_csr(mscratch, 0x00000F00UL);
    if ((uint32_t)read_csr(mscratch) != 0x12340F00UL) {
        return 0x0105UL;
    }
    (void)clear_csr(mscratch, 0x02040300UL);
    if ((uint32_t)read_csr(mscratch) != 0x10300C00UL) {
        return 0x0106UL;
    }
    __asm__ volatile ("csrrwi x0, mscratch, 0x15");
    __asm__ volatile ("csrrsi x0, mscratch, 0x0A");
    __asm__ volatile ("csrrci x0, mscratch, 0x05");
    if ((uint32_t)read_csr(mscratch) != 0x0000001AUL) {
        return 0x0107UL;
    }
    write_csr(mscratch, 0UL);

    /* Verify mcountinhibit (0x320) freezes mcycle and minstret */
    CV32A65X_write_mcountinhibit(CV32A65X_MCOUNTINHIBIT_CY |
                                 CV32A65X_MCOUNTINHIBIT_IR |
                                 CV32A65X_MCOUNTINHIBIT_HPM3);
    uint32_t cy_f0 = (uint32_t)read_csr(mcycle);
    uint32_t ir_f0 = (uint32_t)read_csr(minstret);
    __asm__ volatile ("nop; nop; nop; nop; nop; nop");
    uint32_t cy_f1 = (uint32_t)read_csr(mcycle);
    uint32_t ir_f1 = (uint32_t)read_csr(minstret);
    CV32A65X_write_mcountinhibit(0UL);

    if ((cy_f0 != cy_f1) || (ir_f0 != ir_f1)) {
        return 0x0108UL;
    }

    /* Verify mcycle/minstret and Zicntr unprivileged shadows (cycle/instret) advance */
    uint64_t c0 = CV32A65X_read_mcycle();
    uint64_t i0 = CV32A65X_read_minstret();
    __asm__ volatile ("nop; nop; nop; nop");
    uint64_t uc1 = CV32A65X_read_cycle_csr();
    uint64_t ui1 = CV32A65X_read_instret_csr();
    if ((uc1 <= c0) || (ui1 <= i0)) {
        return 0x0109UL;
    }

    /* Exercise 4 CVA6 Zihpm counters simultaneously (mhpmcounter3..6) */
    volatile uint32_t scratch_mem[4] = { 1U, 2U, 3U, 4U };
    CV32A65X_set_mhpmevent3(CVA6_HPM_NONE);
    CV32A65X_set_mhpmevent4(CVA6_HPM_NONE);
    CV32A65X_set_mhpmevent5(CVA6_HPM_NONE);
    CV32A65X_set_mhpmevent6(CVA6_HPM_NONE);
    CV32A65X_write_mhpmcounter3(0ULL);
    CV32A65X_write_mhpmcounter4(0ULL);
    CV32A65X_write_mhpmcounter5(0ULL);
    CV32A65X_write_mhpmcounter6(0ULL);

    uint32_t loop_n = 7U;
    uint32_t tmp_acc = 0U;
    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        "csrw mhpmevent3, %2\n\t"
        "csrw mhpmevent4, %3\n\t"
        "csrw mhpmevent5, %4\n\t"
        "csrw mhpmevent6, %5\n\t"
        "lw   t0, 0(%6)\n\t"
        "lw   t1, 4(%6)\n\t"
        "lw   t2, 8(%6)\n\t"
        "lw   t3, 12(%6)\n\t"
        "add  %1, t0, t1\n\t"
        "sw   t0, 0(%6)\n\t"
        "sw   t1, 4(%6)\n\t"
        "sw   t2, 8(%6)\n\t"
        "sw   t3, 12(%6)\n\t"
        "1:\n\t"
        "addi %0, %0, -1\n\t"
        "bnez %0, 1b\n\t"
        "csrw mhpmevent3, zero\n\t"
        "csrw mhpmevent4, zero\n\t"
        "csrw mhpmevent5, zero\n\t"
        "csrw mhpmevent6, zero\n\t"
        ".option pop\n\t"
        : "+r"(loop_n), "+r"(tmp_acc)
        : "r"(CVA6_HPM_LOAD_ACCESS),
          "r"(CVA6_HPM_STORE_ACCESS),
          "r"(CVA6_HPM_BRANCH_INSTR),
          "r"(CVA6_HPM_BRANCH_MISPREDICT),
          "r"(scratch_mem)
        : "t0", "t1", "t2", "t3", "memory"
    );

    uint32_t ld_cnt  = (uint32_t)CV32A65X_read_mhpmcounter3();
    uint32_t st_cnt  = (uint32_t)CV32A65X_read_mhpmcounter4();
    uint32_t br_cnt  = (uint32_t)CV32A65X_read_mhpmcounter5();
    uint32_t mis_cnt = (uint32_t)CV32A65X_read_mhpmcounter6();

    g_selftest_report.hpm_load_cnt       = ld_cnt;
    g_selftest_report.hpm_store_cnt      = st_cnt;
    g_selftest_report.hpm_branch_cnt     = br_cnt;
    g_selftest_report.hpm_mispredict_cnt = mis_cnt;

    if ((ld_cnt != 4U) || (st_cnt != 4U) || (br_cnt != 7U) || (tmp_acc != 3U)) {
        return 0x010AUL;
    }

    return 0U;
}

/* ============================================================================
 * Suite 1 (0x0002): Full RV32I ALU, Compares, LUI/AUIPC & 0..31 Barrel Shifts
 * ========================================================================== */
static uint32_t __attribute__((noinline))
rv32i_alu_op_helper(uint32_t a, uint32_t b)
{
    uint32_t sum, diff, x_v, o_v, a_v, slt_v, sltu_v;
    __asm__ volatile (
        "add  %0, %7, %8\n\t"
        "sub  %1, %7, %8\n\t"
        "xor  %2, %7, %8\n\t"
        "or   %3, %7, %8\n\t"
        "and  %4, %7, %8\n\t"
        "slt  %5, %7, %8\n\t"
        "sltu %6, %7, %8\n\t"
        : "=&r"(sum), "=&r"(diff), "=&r"(x_v), "=&r"(o_v),
          "=&r"(a_v), "=&r"(slt_v), "=&r"(sltu_v)
        : "r"(a), "r"(b)
    );
    return (((sum ^ diff) + x_v) ^ (o_v + a_v)) ^ ((slt_v << 16U) | sltu_v);
}

static uint32_t test_rv32i_alu_and_shifts(void)
{
    if (rv32i_alu_op_helper(0x80000000UL, 0x7FFFFFFFUL) != 0x00010002UL) {
        return 0x0201UL;
    }
    if (rv32i_alu_op_helper(0x00000000UL, 0xFFFFFFFFUL) != 0x00000003UL) {
        return 0x0202UL;
    }

    uint32_t imm_check = 0U;
    uint32_t pc_here   = 0U;
    __asm__ volatile (
        "lui   t0, 0x80001\n\t"
        "addi  t0, t0, -2048\n\t"
        "addi  t0, t0, 2047\n\t"
        "slti  t1, t0, 0\n\t"
        "sltiu t2, t0, -1\n\t"
        "xori  t0, t0, -1\n\t"
        "ori   t0, t0, 0x05A\n\t"
        "andi  t0, t0, 0x0FF\n\t"
        "add   t0, t0, t1\n\t"
        "add   %0, t0, t2\n\t"
        "auipc %1, 0\n\t"
        : "=r"(imm_check), "=r"(pc_here)
        :
        : "t0", "t1", "t2"
    );
    if (imm_check != 0x5CUL) {
        return 0x0203UL;
    }
    /* AUIPC must fall within 64 KB AXI4 LSRAM (0x8000_0000 .. 0x8000_FFFF) */
    if ((pc_here < 0x80000000UL) || (pc_here >= 0x80010000UL)) {
        return 0x0204UL;
    }

    const uint32_t neg_pat = 0xA5C38001UL;
    const uint32_t pos_pat = 0x5A3C7FF1UL;

    for (uint32_t sh = 0U; sh < 32U; sh++) {
        uint32_t hw_sll, hw_srl, hw_sra, hw_sra_pos, hw_sll_masked;
        uint32_t sh_plus_32 = sh | 32U;

        __asm__ volatile (
            "sll %0, %5, %7\n\t"
            "srl %1, %5, %7\n\t"
            "sra %2, %5, %7\n\t"
            "sra %3, %6, %7\n\t"
            "sll %4, %5, %8\n\t"
            : "=&r"(hw_sll), "=&r"(hw_srl), "=&r"(hw_sra),
              "=&r"(hw_sra_pos), "=&r"(hw_sll_masked)
            : "r"(neg_pat), "r"(pos_pat), "r"(sh), "r"(sh_plus_32)
        );

        uint32_t exp_sll = (sh == 0U) ? neg_pat : (neg_pat << sh);
        uint32_t exp_srl = (sh == 0U) ? neg_pat : (neg_pat >> sh);
        uint32_t exp_sra = (sh == 0U) ? neg_pat :
                           ((neg_pat >> sh) | (0xFFFFFFFFUL << (32U - sh)));
        uint32_t exp_sra_pos = (sh == 0U) ? pos_pat : (pos_pat >> sh);

        if ((hw_sll != exp_sll) || (hw_sll_masked != exp_sll) ||
            (hw_srl != exp_srl) || (hw_sra != exp_sra) ||
            (hw_sra_pos != exp_sra_pos)) {
            return 0x0210UL + sh;
        }
    }

    return 0U;
}

/* ============================================================================
 * Suite 2 (0x0004): Conditional Branches, JAL/JALR & RAS/BHT/BTB Predictor
 * ========================================================================== */
static uint32_t __attribute__((noinline))
ras_recursive_fib(uint32_t n)
{
    if (n <= 1U) {
        return n;
    }
    return ras_recursive_fib(n - 1U) + ras_recursive_fib(n - 2U);
}

static uint32_t test_branches_and_predictor(void)
{
    uint32_t mask = 0U;
    uint32_t neg_min = 0x80000000UL;
    uint32_t pos_max = 0x7FFFFFFFUL;

    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        "beq  %1, %2, 99f\n\t"
        "beq  %1, %1, 1f\n\t"
        "j    99f\n\t"
        "1: ori %0, %0, 0x01\n\t"

        "bne  %2, %2, 99f\n\t"
        "bne  %1, %2, 2f\n\t"
        "j    99f\n\t"
        "2: ori %0, %0, 0x02\n\t"

        "blt  %2, %1, 99f\n\t"
        "blt  %1, %2, 3f\n\t"
        "j    99f\n\t"
        "3: ori %0, %0, 0x04\n\t"

        "bge  %1, %2, 99f\n\t"
        "bge  %1, %1, 4f\n\t"
        "j    99f\n\t"
        "4: ori %0, %0, 0x08\n\t"

        "bltu %1, %2, 99f\n\t"
        "bltu %2, %1, 5f\n\t"
        "j    99f\n\t"
        "5: ori %0, %0, 0x10\n\t"

        "bgeu %2, %1, 99f\n\t"
        "bgeu %1, %2, 6f\n\t"
        "j    99f\n\t"

        "7:\n\t"
        "ori  %0, %0, 0x40\n\t"
        "j    8f\n\t"

        "6:\n\t"
        "ori  %0, %0, 0x20\n\t"
        "bge  %2, %1, 7b\n\t"
        "j    99f\n\t"

        "8:\n\t"
        "la   t0, 9f\n\t"
        "ori  t0, t0, 1\n\t"
        "jalr t1, 0(t0)\n\t"
        "10:\n\t"
        "j    99f\n\t"
        "9:\n\t"
        "la   t2, 10b\n\t"
        "bne  t1, t2, 99f\n\t"
        "ori  %0, %0, 0x80\n\t"
        "99:\n\t"
        ".option pop\n\t"
        : "+r"(mask)
        : "r"(neg_min), "r"(pos_max)
        : "t0", "t1", "t2"
    );

    if (mask != 0xFFUL) {
        return 0x0301UL;
    }

    /* Exercise CVA6 Return Address Stack (RAS) + BHT/BTB across nested recursion */
    if (ras_recursive_fib(10U) != 55UL) {
        return 0x0302UL;
    }

    return 0U;
}

/* ============================================================================
 * Suite 3 (0x0008): CVA6 Scoreboard RAW Forwarding & Pipeline Stalls
 * ========================================================================== */
static uint32_t test_scoreboard_and_hazards(void)
{
    volatile uint32_t mem_vals[4];
    mem_vals[0] = 0x13572468UL;
    mem_vals[1] = 0x00000007UL;
    mem_vals[2] = 0x00000009UL;
    mem_vals[3] = 0U;

    uint32_t out_res = 0U;
    uint32_t stalls  = 0U;

    CV32A65X_write_mhpmcounter3(0ULL);

    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        "csrw mhpmevent3, %3\n\t"

        "li   t0, 0x10\n\t"
        "addi t1, t0, 0x05\n\t"
        "add  t2, t1, t0\n\t"
        "sub  t3, t2, t1\n\t"
        "slli t3, t3, 2\n\t"

        "lw   t4, 0(%2)\n\t"
        "add  t3, t3, t4\n\t"

        "lw   t5, 4(%2)\n\t"
        "mul  t5, t5, %4\n\t"
        "add  t3, t3, t5\n\t"
        "lw   t6, 8(%2)\n\t"
        "divu t5, t5, t6\n\t"
        "sub  t3, t3, t5\n\t"

        "la   t0, 1f\n\t"
        "sw   t0, 12(%2)\n\t"
        "lw   t1, 12(%2)\n\t"
        "jalr t0, 0(t1)\n\t"
        "addi t3, zero, 0\n\t"
        "1:\n\t"

        "csrw mscratch, t3\n\t"
        "csrr %0, mscratch\n\t"
        "csrw mscratch, zero\n\t"

        "csrw mhpmevent3, zero\n\t"
        "csrr %1, mhpmcounter3\n\t"
        ".option pop\n\t"
        : "=&r"(out_res), "=&r"(stalls)
        : "r"(mem_vals),
          "r"(CVA6_HPM_PIPELINE_STALL),
          "r"(11UL)
        : "t0", "t1", "t2", "t3", "t4", "t5", "t6", "memory"
    );

    g_selftest_report.hpm_stall_cnt = stalls;

    if (out_res != 0x135724EDUL) {
        return 0x0401UL;
    }
    if (stalls == 0U) {
        return 0x0402UL;
    }

    return 0U;
}

/* ============================================================================
 * Suite 4 (0x0010): AXI4 LSU Byte Lanes & CVA6 Store Buffer Interlock
 * ========================================================================== */
static uint32_t test_axi_lsu_and_store_buffer(void)
{
    volatile uint32_t *wptr = (volatile uint32_t *)g_lsu_buf;
    for (uint32_t i = 0U; i < 16U; i++) {
        wptr[i] = 0UL;
    }

    /* 4a. Aligned byte stores (SB) across all 4 AXI4 WSTRB lanes */
    g_lsu_buf[0] = 0x81U;
    g_lsu_buf[1] = 0x7EU;
    g_lsu_buf[2] = 0xF0U;
    g_lsu_buf[3] = 0x3CU;
    if (wptr[0] != 0x3CF07E81UL) {
        return 0x0501UL;
    }

    volatile int8_t *sb_ptr = (volatile int8_t *)g_lsu_buf;
    if (((int32_t)sb_ptr[0] != -127L) || ((int32_t)sb_ptr[1] != 126L) ||
        ((int32_t)sb_ptr[2] != -16L)  || ((uint32_t)g_lsu_buf[2] != 0xF0UL)) {
        return 0x0502UL;
    }

    /* 4b. Aligned halfword stores (SH) across WSTRB 0011 and 1100 */
    volatile uint16_t *uh_ptr = (volatile uint16_t *)&g_lsu_buf[4];
    volatile int16_t  *sh_ptr = (volatile int16_t *)&g_lsu_buf[4];
    uh_ptr[0] = 0x8005U;
    uh_ptr[1] = 0x7FFAU;
    if ((wptr[1] != 0x7FFA8005UL) ||
        ((int32_t)sh_ptr[0] != -32763L) || ((int32_t)sh_ptr[1] != 32762L)) {
        return 0x0503UL;
    }

    /* 4c. Back-to-back store queue draining (NrStoreInFlight = 2) + immediate
     *     same-page narrow-load dependency (page_offset_matches interlock)
     */
    volatile uint32_t *sbuf = &wptr[4];
    uint32_t b0, b1, b2, b3, h0, h1;
    __asm__ volatile (
        "sw  %6,  0(%10)\n\t"
        "sw  %7,  4(%10)\n\t"
        "sw  %8,  8(%10)\n\t"
        "sw  %9, 12(%10)\n\t"
        "lbu %0,  0(%10)\n\t"
        "lbu %1,  5(%10)\n\t"
        "lbu %2, 10(%10)\n\t"
        "lbu %3, 15(%10)\n\t"
        "lhu %4,  2(%10)\n\t"
        "lhu %5, 12(%10)\n\t"
        : "=&r"(b0), "=&r"(b1), "=&r"(b2), "=&r"(b3), "=&r"(h0), "=&r"(h1)
        : "r"(0x11223344UL), "r"(0x55667788UL), "r"(0x99AABBCCUL), "r"(0xDDEEFF01UL),
          "r"(sbuf)
        : "memory"
    );

    if ((b0 != 0x44UL) || (b1 != 0x77UL) || (b2 != 0xAAUL) || (b3 != 0xDDUL) ||
        (h0 != 0x1122UL) || (h1 != 0xFF01UL)) {
        return 0x0504UL;
    }

    return 0U;
}

/* ============================================================================
 * Suite 5 (0x0020): Zifencei Dynamic Code Patching & Frontend Fetch Flush
 * ========================================================================== */
typedef uint32_t (*jit_fn_t)(uint32_t);

static uint32_t test_zifencei(void)
{
    /* Sequence 1: addi a0, a0, 19 (0x01350513); addi a0, a0, 23 (0x01750513); ret (0x00008067) */
    g_jit_buf[0] = 0x01350513UL;
    g_jit_buf[1] = 0x01750513UL;
    g_jit_buf[2] = 0x00008067UL;
    __asm__ volatile ("fence.i" ::: "memory");

    jit_fn_t fn = (jit_fn_t)(uintptr_t)g_jit_buf;
    if (fn(100UL) != 142UL) {
        return 0x0601UL;
    }

    /* Patch in-place: addi a0, a0, -30 (0xFE250513); ret (0x00008067) */
    g_jit_buf[0] = 0xFE250513UL;
    g_jit_buf[1] = 0x00008067UL;
    __asm__ volatile ("fence.i" ::: "memory");

    if (fn(100UL) != 70UL) {
        return 0x0602UL;
    }

    g_selftest_report.zifencei_runs = 2U;
    return 0U;
}

/* ============================================================================
 * Suite 6 (0x0040): RV32C Quadrants, +2 Word-Straddling Fetch & All 11 Zcb Ops
 * ========================================================================== */
static uint32_t test_rv32c_and_zcb(void)
{
    uint32_t rvc_out = 0U;

    /* Test RV32C instructions + deliberate +2 halfword-aligned 32-bit instructions
     * straddling 32-bit OBI/AXI fetch words (exercising CVA6 instr_realign).
     */
    __asm__ volatile (
        ".option push\n\t"
        ".balign 4\n\t"
        ".option rvc\n\t"
        "c.li   a4, 12\n\t"          /* 2B @ +0 (misaligns following 32b insn to +2!) */
        ".option norvc\n\t"
        "addi   a5, a4, 30\n\t"      /* 4B @ +2..+5 (straddles 32b fetch boundary!) */
        "add    a5, a5, a4\n\t"      /* 4B @ +6..+9 (also straddles fetch boundary!) */
        ".option rvc\n\t"
        "c.slli a5, 1\n\t"           /* 2B @ +10 -> 108 */
        "c.addi a5, -8\n\t"          /* 2B -> 100 */
        "c.mv   %0, a5\n\t"
        ".option pop\n\t"
        : "=r"(rvc_out)
        :
        : "a4", "a5"
    );
    if (rvc_out != 100UL) {
        return 0x0701UL;
    }

    /* Verify all 11 ratified Zcb 16-bit compressed instructions in CVA6 */
    uint32_t zcb_cnt = 0U;

    if (hw_zcb_c_zext_b(0x123456ABUL) != 0x000000ABUL) { return 0x0710UL; }
    zcb_cnt++;
    if (hw_zcb_c_sext_b(0x00000085UL) != -123L)        { return 0x0711UL; }
    zcb_cnt++;
    if (hw_zcb_c_zext_h(0xCAFEBEEFUL) != 0x0000BEEFUL) { return 0x0712UL; }
    zcb_cnt++;
    if (hw_zcb_c_sext_h(0x00008004UL) != -32764L)      { return 0x0713UL; }
    zcb_cnt++;
    if (hw_zcb_c_not(0xA5A50F0FUL)    != 0x5A5AF0F0UL) { return 0x0714UL; }
    zcb_cnt++;
    if (hw_zcb_c_mul(12345UL, 6789UL) != 83810205UL)   { return 0x0715UL; }
    zcb_cnt++;

    volatile uint8_t __attribute__((aligned(4))) zcb_mem[8] = {
        0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U, 0x77U, 0x88U
    };
    hw_zcb_c_sb_off3(zcb_mem, 0xFEU);
    zcb_cnt++;
    if ((zcb_mem[3] != 0xFEU) || (hw_zcb_c_lbu_off3(zcb_mem) != 0xFEUL)) {
        return 0x0716UL;
    }
    zcb_cnt++;

    hw_zcb_c_sh_off2(zcb_mem, 0x8102U);
    zcb_cnt++;
    if (hw_zcb_c_lhu_off2(zcb_mem) != 0x00008102UL) {
        return 0x0717UL;
    }
    zcb_cnt++;
    if (hw_zcb_c_lh_off2(zcb_mem) != (int32_t)0xFFFF8102UL) {
        return 0x0718UL;
    }
    zcb_cnt++;

    g_selftest_report.zcb_ops_verified = zcb_cnt;
    return 0U;
}

/* ============================================================================
 * Suite 7 (0x0080): RV32M Multiplier Torture (2,048 Ops vs RV32I Reference)
 * ========================================================================== */
static uint32_t test_rv32m_multiplier(void)
{
    uint32_t checked = 0U;

    for (uint32_t i = 0U; i < 16U; i++) {
        for (uint32_t j = 0U; j < 16U; j++) {
            uint32_t a = g_corner_operands[i];
            uint32_t b = g_corner_operands[j];
            if ((hw_mul(a, b)    != sw_ref_mul(a, b))    ||
                (hw_mulh(a, b)   != sw_ref_mulh(a, b))   ||
                (hw_mulhsu(a, b) != sw_ref_mulhsu(a, b)) ||
                (hw_mulhu(a, b)  != sw_ref_mulhu(a, b))) {
                return 0x0800UL | (i << 4U) | j;
            }
            checked += 4U;
        }
    }

    uint32_t seed = 0xC0A60602UL;
    for (uint32_t k = 0U; k < 256U; k++) {
        uint32_t a = prng_next(&seed);
        uint32_t b = prng_next(&seed);
        if ((hw_mul(a, b)    != sw_ref_mul(a, b))    ||
            (hw_mulh(a, b)   != sw_ref_mulh(a, b))   ||
            (hw_mulhsu(a, b) != sw_ref_mulhsu(a, b)) ||
            (hw_mulhu(a, b)  != sw_ref_mulhu(a, b))) {
            return 0x0880UL | (k & 0x7FUL);
        }
        checked += 4U;
    }

    g_selftest_report.mult_vectors_checked = checked;
    return 0U;
}

/* ============================================================================
 * Suite 8 (0x0100): RV32M Serial Divider Torture (2,048 Ops vs RV32I Ref)
 * ========================================================================== */
static uint32_t test_rv32m_divider(void)
{
    uint32_t checked = 0U;

    for (uint32_t i = 0U; i < 16U; i++) {
        for (uint32_t j = 0U; j < 16U; j++) {
            uint32_t a = g_corner_operands[i];
            uint32_t b = g_corner_operands[j];
            uint32_t sq, sr, uq, ur;
            sw_sdivrem32(a, b, &sq, &sr);
            sw_udivrem32(a, b, &uq, &ur);
            if ((hw_div(a, b)  != sq) || (hw_rem(a, b)  != sr) ||
                (hw_divu(a, b) != uq) || (hw_remu(a, b) != ur)) {
                return 0x0900UL | (i << 4U) | j;
            }
            checked += 4U;
        }
    }

    uint32_t seed = 0x5EE1D173UL;
    for (uint32_t k = 0U; k < 256U; k++) {
        uint32_t a = prng_next(&seed);
        uint32_t b = prng_next(&seed) >> (k & 31U);
        uint32_t sq, sr, uq, ur;
        sw_sdivrem32(a, b, &sq, &sr);
        sw_udivrem32(a, b, &uq, &ur);
        if ((hw_div(a, b)  != sq) || (hw_rem(a, b)  != sr) ||
            (hw_divu(a, b) != uq) || (hw_remu(a, b) != ur)) {
            return 0x0980UL | (k & 0x7FUL);
        }
        checked += 4U;
    }

    g_selftest_report.div_vectors_checked = checked;
    return 0U;
}

/* ============================================================================
 * Suite 9 (0x0200): RV32B Bit-Manipulation (All 32 Zba + Zbb + Zbc + Zbs Ops)
 * ========================================================================== */
static uint32_t sw_ref_clz(uint32_t x)
{
    if (x == 0U) { return 32U; }
    uint32_t n = 0U;
    while ((x & 0x80000000UL) == 0UL) { n++; x <<= 1U; }
    return n;
}

static uint32_t sw_ref_ctz(uint32_t x)
{
    if (x == 0U) { return 32U; }
    uint32_t n = 0U;
    while ((x & 1UL) == 0UL) { n++; x >>= 1U; }
    return n;
}

static uint32_t sw_ref_cpop(uint32_t x)
{
    uint32_t n = 0U;
    while (x != 0U) { n += (x & 1UL); x >>= 1U; }
    return n;
}

static void sw_ref_clmul32(uint32_t a, uint32_t b,
                           uint32_t *lo_out, uint32_t *hi_out, uint32_t *rev_out)
{
    uint32_t lo = 0U, hi = 0U, rev = 0U;
    for (uint32_t i = 0U; i < 32U; i++) {
        if (((b >> i) & 1UL) != 0UL) {
            lo ^= (a << i);
            if (i > 0U) {
                hi  ^= (a >> (32U - i));
            }
            rev ^= (a >> (31U - i));
        }
    }
    *lo_out  = lo;
    *hi_out  = hi;
    *rev_out = rev;
}

static uint32_t test_rv32b_bitmanip(void)
{
    uint32_t ops_ok = 0U;

    for (uint32_t i = 0U; i < 16U; i++) {
        uint32_t a = g_corner_operands[i];
        uint32_t b = g_corner_operands[(i * 5U + 3U) & 15U];
        uint32_t sh = (b & 31U);

        /* Zba */
        if (hw_zba_sh1add(a, b) != ((a << 1U) + b)) { return 0x0A01UL; }
        if (hw_zba_sh2add(a, b) != ((a << 2U) + b)) { return 0x0A02UL; }
        if (hw_zba_sh3add(a, b) != ((a << 3U) + b)) { return 0x0A03UL; }

        /* Zbb logical, count, min/max, sign/zero extend, rotate */
        if (hw_zbb_andn(a, b) != (a & (~b)))        { return 0x0A04UL; }
        if (hw_zbb_orn(a, b)  != (a | (~b)))        { return 0x0A05UL; }
        if (hw_zbb_xnor(a, b) != (~(a ^ b)))        { return 0x0A06UL; }
        if (hw_zbb_clz(a)     != sw_ref_clz(a))     { return 0x0A07UL; }
        if (hw_zbb_ctz(a)     != sw_ref_ctz(a))     { return 0x0A08UL; }
        if (hw_zbb_cpop(a)    != sw_ref_cpop(a))    { return 0x0A09UL; }

        int32_t sa = (int32_t)a, sb = (int32_t)b;
        if (hw_zbb_min(sa, sb)  != ((sa < sb) ? sa : sb)) { return 0x0A0AUL; }
        if (hw_zbb_max(sa, sb)  != ((sa > sb) ? sa : sb)) { return 0x0A0BUL; }
        if (hw_zbb_minu(a, b)   != ((a  < b)  ? a  : b))  { return 0x0A0CUL; }
        if (hw_zbb_maxu(a, b)   != ((a  > b)  ? a  : b))  { return 0x0A0DUL; }
        if (hw_zbb_sext_b(a)    != (int32_t)(int8_t)(a & 0xFFU))   { return 0x0A0EUL; }
        if (hw_zbb_sext_h(a)    != (int32_t)(int16_t)(a & 0xFFFFU)){ return 0x0A0FUL; }
        if (hw_zbb_zext_h(a)    != (a & 0xFFFFUL))                 { return 0x0A10UL; }

        uint32_t exp_rol = (sh == 0U) ? a : ((a << sh) | (a >> (32U - sh)));
        uint32_t exp_ror = (sh == 0U) ? a : ((a >> sh) | (a << (32U - sh)));
        if (hw_zbb_rol(a, b) != exp_rol) { return 0x0A11UL; }
        if (hw_zbb_ror(a, b) != exp_ror) { return 0x0A12UL; }

        /* Zbc carry-less multiplication */
        uint32_t exp_cl, exp_ch, exp_cr;
        sw_ref_clmul32(a, b, &exp_cl, &exp_ch, &exp_cr);
        if (hw_zbc_clmul(a, b)  != exp_cl) { return 0x0A13UL; }
        if (hw_zbc_clmulh(a, b) != exp_ch) { return 0x0A14UL; }
        if (hw_zbc_clmulr(a, b) != exp_cr) { return 0x0A15UL; }

        /* Zbs register single-bit ops */
        if (hw_zbs_bclr(a, b) != (a & ~(1UL << sh)))   { return 0x0A16UL; }
        if (hw_zbs_bext(a, b) != ((a >> sh) & 1UL))    { return 0x0A17UL; }
        if (hw_zbs_binv(a, b) != (a ^ (1UL << sh)))    { return 0x0A18UL; }
        if (hw_zbs_bset(a, b) != (a | (1UL << sh)))    { return 0x0A19UL; }

        ops_ok += 25U;
    }

    /* Immediate Zbb (rori, orc.b, rev8) & Zbs (bclri, bexti, binvi, bseti) */
    uint32_t pat = 0x120080ABUL;
    if (HW_ZBB_RORI(pat, 8) != 0xAB120080UL)  { return 0x0A20UL; }
    if (hw_zbb_orc_b(pat)   != 0xFF00FFFFUL)  { return 0x0A21UL; }
    if (hw_zbb_rev8(pat)    != 0xAB800012UL)  { return 0x0A22UL; }
    if (HW_ZBS_BCLRI(pat, 7) != 0x1200802BUL) { return 0x0A23UL; }
    if (HW_ZBS_BEXTI(pat, 15)!= 1UL)          { return 0x0A24UL; }
    if (HW_ZBS_BINVI(pat, 16)!= 0x120180ABUL) { return 0x0A25UL; }
    if (HW_ZBS_BSETI(pat, 20)!= 0x121080ABUL) { return 0x0A26UL; }
    ops_ok += 7U;

    g_selftest_report.bitmanip_ops_checked = ops_ok;
    return 0U;
}

/* ============================================================================
 * Suite 10 (0x0400): CV-X-IF Coprocessor Runtime Probe & Execution
 * ========================================================================== */
uint32_t CV32A65X_probe_cvxif_coprocessor(void)
{
    uint32_t before = g_illegal_count;
    g_last_exc_cause = 0U;
    g_last_exc_tval  = 0U;
    g_expect_illegal = 1U;
    hw_cvxif_cus_nop();
    g_expect_illegal = 0U;
    return (g_illegal_count == before) ? 1U : 0U;
}

static uint32_t test_cvxif_coprocessor(void)
{
    uint32_t present = CV32A65X_probe_cvxif_coprocessor();
    g_selftest_report.cvxif_copro_detected = present;

    if (present == 0U) {
        /* CVXIF_COPRO_EN == 0 (*_OPTIMIZED): verify custom-3 cleanly raised
         * EXC_ILLEGAL_INSTR with exact mtval == 0x0000007B (cus_nop).
         */
        if ((g_last_exc_cause != EXC_ILLEGAL_INSTR) ||
            ((uint32_t)g_last_exc_tval != CVXIF_CUS_NOP_ENCODING)) {
            return 0x0B01UL;
        }
        g_selftest_report.cvxif_ops_checked = 0U;
        return 0U;
    }

    /* CVXIF_COPRO_EN == 1 (*_ORIG): exercise stateless, stateful & long-latency ops */
    uint32_t ops = 1U;
    if (hw_cvxif_cus_add(0x12340000UL, 0x00005678UL) != 0x12345678UL) { return 0x0B10UL; }
    ops++;
    if (hw_cvxif_cus_double_rs1(0x13572468UL) != 0x26AE48D0UL)        { return 0x0B11UL; }
    ops++;

    hw_cvxif_cus_acc_set(100UL);
    ops++;
    if (hw_cvxif_cus_acc_get() != 100UL)                              { return 0x0B12UL; }
    ops++;
    if (hw_cvxif_cus_acc_add(55UL) != 155UL)                          { return 0x0B13UL; }
    ops++;
    if (hw_cvxif_cus_acc_get() != 155UL)                              { return 0x0B14UL; }
    ops++;

    if (hw_cvxif_cus_mul_long(12345UL, 6789UL) != 83810205UL)         { return 0x0B15UL; }
    ops++;
    if (hw_cvxif_cus_macc_long(10UL, 20UL) != 355UL)                  { return 0x0B16UL; }
    ops++;
    if (hw_cvxif_cus_acc_get() != 355UL)                              { return 0x0B17UL; }
    ops++;
    if (hw_cvxif_cus_wait(0xCAFE1234UL, 5UL) != 0xCAFE1234UL)         { return 0x0B18UL; }
    ops++;
    if (hw_cvxif_cus_wait(0xA600BEEFUL, 12UL) != 0xA600BEEFUL)        { return 0x0B19UL; }
    ops++;

    g_selftest_report.cvxif_ops_checked = ops;
    return 0U;
}

/* ============================================================================
 * Suite 11 (0x0800): Synchronous Exceptions & Precise mtval (TvalEn = 1)
 * ========================================================================== */
static uint32_t test_exceptions_and_mtval(void)
{
    uint32_t ec0 = g_ecall_count;
    g_expect_ecall = 1U;
    __asm__ volatile ("ecall" ::: "memory");
    g_expect_ecall = 0U;
    if ((g_ecall_count != (ec0 + 1U)) || (g_last_exc_cause != EXC_ECALL_FROM_M)) {
        return 0x0C01UL;
    }

    /* 16-bit compressed illegal instruction (0x0000) */
    uint32_t il0 = g_illegal_count;
    g_expect_illegal = 1U;
    __asm__ volatile (".2byte 0x0000" ::: "memory");
    g_expect_illegal = 0U;
    if ((g_illegal_count != (il0 + 1U)) || (g_last_illegal_len != 2U)) {
        return 0x0C02UL;
    }

    /* 32-bit illegal instruction (0xFFFFFFFF) -> verify mtval == 0xFFFFFFFF */
    il0 = g_illegal_count;
    g_expect_illegal = 1U;
    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        ".4byte 0xFFFFFFFF\n\t"
        ".option pop\n\t"
        ::: "memory"
    );
    g_expect_illegal = 0U;
    if ((g_illegal_count != (il0 + 1U)) ||
        (g_last_illegal_len != 4U)      ||
        ((uint32_t)g_last_exc_tval != 0xFFFFFFFFUL)) {
        return 0x0C03UL;
    }

    /* Unimplemented time CSR (0xC01) traps to M-mode emulation via ILLEGAL_INSTR */
    il0 = g_illegal_count;
    uint32_t dummy_t = 0U;
    g_expect_illegal = 1U;
    __asm__ volatile ("csrr %0, 0xC01" : "=r"(dummy_t));
    g_expect_illegal = 0U;
    (void)dummy_t;
    if (g_illegal_count != (il0 + 1U)) {
        return 0x0C04UL;
    }

    /* Precise Misaligned Load & Store Traps + exact faulting virtual address in mtval */
    volatile uint8_t *ua_base = &g_lsu_buf[32];
    uint32_t mis0 = g_misaligned_count;
    uint32_t tmp_v = 0x12345678UL;

    g_expect_misaligned = 1U;
    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        "lhu %0, 1(%1)\n\t"
        ".option pop\n\t"
        : "+r"(tmp_v) : "r"(ua_base) : "memory"
    );
    g_expect_misaligned = 0U;
    if ((g_misaligned_count != (mis0 + 1U))      ||
        (g_last_exc_cause != EXC_LOAD_MISALIGNED)||
        (g_last_exc_tval  != (uintptr_t)(ua_base + 1U))) {
        return 0x0C05UL;
    }

    g_expect_misaligned = 1U;
    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        "lw %0, 2(%1)\n\t"
        ".option pop\n\t"
        : "+r"(tmp_v) : "r"(ua_base) : "memory"
    );
    g_expect_misaligned = 0U;
    if ((g_misaligned_count != (mis0 + 2U))      ||
        (g_last_exc_cause != EXC_LOAD_MISALIGNED)||
        (g_last_exc_tval  != (uintptr_t)(ua_base + 2U))) {
        return 0x0C06UL;
    }

    g_expect_misaligned = 1U;
    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        "sh %0, 1(%1)\n\t"
        ".option pop\n\t"
        :: "r"(tmp_v), "r"(ua_base) : "memory"
    );
    g_expect_misaligned = 0U;
    if ((g_misaligned_count != (mis0 + 3U))       ||
        (g_last_exc_cause != EXC_STORE_MISALIGNED)||
        (g_last_exc_tval  != (uintptr_t)(ua_base + 1U))) {
        return 0x0C07UL;
    }

    g_expect_misaligned = 1U;
    __asm__ volatile (
        ".option push\n\t"
        ".option norvc\n\t"
        "sw %0, 3(%1)\n\t"
        ".option pop\n\t"
        :: "r"(tmp_v), "r"(ua_base) : "memory"
    );
    g_expect_misaligned = 0U;
    if ((g_misaligned_count != (mis0 + 4U))       ||
        (g_last_exc_cause != EXC_STORE_MISALIGNED)||
        (g_last_exc_tval  != (uintptr_t)(ua_base + 3U))) {
        return 0x0C08UL;
    }

    g_selftest_report.ecall_trap_count      = g_ecall_count;
    g_selftest_report.illegal_trap_count    = g_illegal_count;
    g_selftest_report.misaligned_trap_count = g_misaligned_count;
    return 0U;
}

/* ============================================================================
 * Suite 12 (0x1000): Interrupt Controller, MEIP>MSIP>MTIP Priority & mtvec Modes
 * ========================================================================== */
static uint32_t test_irq_controller_and_modes(void)
{
    CV32A65X_disable_interrupts();
    CV32A65X_systick_stop();
    CV32A65X_clear_soft_irq();

    /* 12a. HAL critical section masking test */
    uint32_t s0 = g_soft_irq_hits;
    psr_t saved_psr = HAL_disable_interrupts();
    CV32A65X_enable_local_irq(CV32A65X_SOFT_IRQn);
    MSIP = 1U;
    CV32A65X_delay_cycles(32ULL);
    if ((g_soft_irq_hits != s0) || (((uint32_t)read_csr(mip) & MIP_MSIP) == 0UL)) {
        CV32A65X_clear_soft_irq();
        HAL_restore_interrupts(saved_psr);
        return 0x0D01UL;
    }
    CV32A65X_enable_interrupts();
    CV32A65X_delay_cycles(64ULL);
    CV32A65X_disable_interrupts();
    if (g_soft_irq_hits != (s0 + 1U)) {
        return 0x0D02UL;
    }

    /* 12b. Simultaneous 3-Way M-Mode Priority Arbitration:
     *      Verify CVA6 RISC-V precedence: MEIP (0xB) > MSIP (0x3) > MTIP (0x7)
     */
    uint32_t has_fab = (FAB_PERIPH_REG(FAB_REG_ID_VERSION) == FAB_PERIPH_ID_EXPECTED) ? 1U : 0U;
    g_irq_order_log    = 0U;
    g_record_irq_order = 1U;

    if (has_fab != 0U) {
        g_selftest_ext_irq_probe = 1U;
        FAB_PERIPH_REG(FAB_REG_TMR_CTRL)      = FAB_TMR_CTRL_SOFT_RST;
        FAB_PERIPH_REG(FAB_REG_IRQ_CLEAR)     = 0x0001FFFFUL;
        FAB_PERIPH_REG(FAB_REG_IRQ_ENABLE)    = (1UL << 16U);
        FAB_PERIPH_REG(FAB_REG_IRQ_FORCE_SET) = (1UL << 16U);
        CV32A65X_enable_local_irq(CV32A65X_EXT_IRQn | CV32A65X_SOFT_IRQn | CV32A65X_TIMER_IRQn);
    } else {
        CV32A65X_enable_local_irq(CV32A65X_SOFT_IRQn | CV32A65X_TIMER_IRQn);
    }

    MSIP = 1U;
    CV32A65X_write_mtimecmp(0ULL);
    CV32A65X_delay_cycles(32ULL);

    uint32_t exp_mip = MIP_MSIP | MIP_MTIP | ((has_fab != 0U) ? MIP_MEIP : 0UL);
    if (((uint32_t)read_csr(mip) & exp_mip) != exp_mip) {
        g_record_irq_order       = 0U;
        g_selftest_ext_irq_probe = 0U;
        CV32A65X_systick_stop();
        CV32A65X_clear_soft_irq();
        return 0x0D03UL;
    }

    CV32A65X_enable_interrupts();
    CV32A65X_delay_cycles(128ULL);
    CV32A65X_disable_interrupts();

    g_record_irq_order       = 0U;
    g_selftest_ext_irq_probe = 0U;
    CV32A65X_systick_stop();
    CV32A65X_clear_soft_irq();
    CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn | CV32A65X_SOFT_IRQn | CV32A65X_TIMER_IRQn);

    g_selftest_report.irq_priority_order = g_irq_order_log;
    uint32_t exp_order = (has_fab != 0U) ? 0x0B37UL : 0x0037UL;
    if (g_irq_order_log != exp_order) {
        return 0x0D04UL;
    }

    /* 12c. Runtime Direct Mode (mtvec.MODE=0) <-> 256B Vectored Mode (MODE=1) switch */
    uint32_t vec_base = CV32A65X_read_mtvec_base();
    CV32A65X_set_mtvec(vec_base, CV32A65X_MTVEC_MODE_DIRECT);
    if (((uint32_t)read_csr(mtvec) & 0x3UL) != CV32A65X_MTVEC_MODE_DIRECT) {
        CV32A65X_set_mtvec(vec_base, CV32A65X_MTVEC_MODE_VECTOR);
        return 0x0D05UL;
    }

    uint32_t ec_before = g_ecall_count;
    uint32_t sw_before = g_soft_irq_hits;

    g_expect_ecall = 1U;
    __asm__ volatile ("ecall" ::: "memory");
    g_expect_ecall = 0U;

    CV32A65X_enable_local_irq(CV32A65X_SOFT_IRQn);
    CV32A65X_enable_interrupts();
    MSIP = 1U;
    CV32A65X_delay_cycles(64ULL);
    CV32A65X_disable_interrupts();
    CV32A65X_disable_local_irq(CV32A65X_SOFT_IRQn);

    /* Restore 256-byte aligned Vectored Mode (1) */
    CV32A65X_set_mtvec(vec_base, CV32A65X_MTVEC_MODE_VECTOR);
    if (((uint32_t)read_csr(mtvec) & 0xFFUL) != 0x01UL) {
        return 0x0D06UL;
    }

    uint32_t d_traps = (g_ecall_count - ec_before) + (g_soft_irq_hits - sw_before);
    g_selftest_report.direct_mode_traps  = d_traps;
    g_selftest_report.ecall_trap_count   = g_ecall_count;
    g_selftest_report.soft_irq_count     = g_soft_irq_hits;
    g_selftest_report.systick_irq_count  = g_systick_irq_hits;
    g_selftest_report.ext_irq_probe_count= g_ext_irq_probe_hits;

    if (d_traps != 2U) {
        return 0x0D07UL;
    }

    return 0U;
}

/* ============================================================================
 * Suite 13 (0x2000): CLINT Dynamic Prescaler, 64-Bit MTIME & WFI Sleep/Wakeup
 * ========================================================================== */
static uint32_t test_clint_and_wfi(void)
{
    CV32A65X_disable_interrupts();
    CV32A65X_systick_stop();

    /* 13a. Dynamic MTIME_PRESCALER scaling ratio verification (4 vs 32 -> ~8x) */
    CV32A65X_set_mtime_prescaler(4U);
    uint64_t t_fast0 = CV32A65X_read_mtime();
    CV32A65X_delay_cycles(4096ULL);
    uint64_t d_fast = CV32A65X_read_mtime() - t_fast0;

    CV32A65X_set_mtime_prescaler(32U);
    uint64_t t_slow0 = CV32A65X_read_mtime();
    CV32A65X_delay_cycles(4096ULL);
    uint64_t d_slow = CV32A65X_read_mtime() - t_slow0;

    /* Restore hardware boot prescaler (1 MHz mtime tick) */
    CV32A65X_set_mtime_prescaler(g_boot_mtime_prescaler);

    if ((d_slow == 0ULL) || (d_fast < (d_slow * 5ULL)) || (d_fast > (d_slow * 12ULL))) {
        return 0x0E01UL;
    }

    /* 13b. Two WFI sleep -> CLINT MTIMECMP timer interrupt wakeups */
    uint32_t wfi_ok = 0U;
    for (uint32_t k = 0U; k < 2U; k++) {
        uint32_t tmr_before = g_systick_irq_hits;
        uint64_t now = CV32A65X_read_mtime();
        CV32A65X_write_mtimecmp(now + 25ULL);
        CV32A65X_enable_local_irq(CV32A65X_TIMER_IRQn);
        CV32A65X_enable_interrupts();

        __asm__ volatile ("wfi" ::: "memory");

        uint64_t guard = CV32A65X_read_mcycle();
        while (g_systick_irq_hits == tmr_before) {
            if ((CV32A65X_read_mcycle() - guard) > 20000ULL) {
                CV32A65X_disable_interrupts();
                CV32A65X_systick_stop();
                return 0x0E02UL;
            }
        }
        CV32A65X_disable_interrupts();
        CV32A65X_systick_stop();
        wfi_ok++;
    }

    g_selftest_report.wfi_wakeup_count  = wfi_ok;
    g_selftest_report.systick_irq_count = g_systick_irq_hits;
    return 0U;
}

/* ============================================================================
 * Suite 14 (0x4000): 8-Entry RISC-V PMP (G=1, TOR Lock & M-Mode R/W/X Faults)
 * ========================================================================== */
static uint32_t test_pmp_8entry_protection(void)
{
    const uintptr_t lo_addr = (uintptr_t)&g_pmp_guard_buf[0];
    const uintptr_t hi_addr = (uintptr_t)&g_pmp_guard_buf[4];
    const uint32_t  lo_pmp  = (uint32_t)(lo_addr >> 2U);
    const uint32_t  hi_pmp  = (uint32_t)(hi_addr >> 2U);

    uint32_t cfg1_init = (uint32_t)read_csr(pmpcfg1);
    const uint32_t entry7_already_locked = ((cfg1_init & 0x80000000UL) != 0UL) ? 1U : 0U;

    /* 14a. Unlocked CSR read/write across entries 0..5 (and 0..7 on cold boot),
     *      G=1 (8-byte granularity) bit-0 masking, WARL checks, and 0-hardwiring
     *      of unimplemented entry 8 (pmpaddr8 / pmpcfg2).
     */
    write_csr(pmpcfg0, 0UL);
    if (entry7_already_locked == 0U) {
        write_csr(pmpcfg1, 0UL);
    }

    write_csr(pmpaddr0, 0x20001003UL);
    write_csr(pmpaddr1, 0x20001103UL);
    write_csr(pmpaddr2, 0x20001203UL);
    write_csr(pmpaddr3, 0x20001303UL);
    write_csr(pmpaddr4, 0x20001403UL);
    write_csr(pmpaddr5, 0x20001503UL);
    if (entry7_already_locked == 0U) {
        write_csr(pmpaddr6, 0x20001603UL);
        write_csr(pmpaddr7, 0x20001703UL);
    }
    write_csr(pmpaddr8, 0xFFFFFFFFUL);
    write_csr(pmpcfg2,  0xFFFFFFFFUL);

    if ((read_csr(pmpaddr0) != 0x20001002UL) ||
        (read_csr(pmpaddr1) != 0x20001102UL) ||
        (read_csr(pmpaddr2) != 0x20001202UL) ||
        (read_csr(pmpaddr3) != 0x20001302UL) ||
        (read_csr(pmpaddr4) != 0x20001402UL) ||
        (read_csr(pmpaddr5) != 0x20001502UL)) {
        return 0x0F01UL;
    }
    if (entry7_already_locked == 0U) {
        if ((read_csr(pmpaddr6) != 0x20001602UL) ||
            (read_csr(pmpaddr7) != 0x20001702UL)) {
            return 0x0F02UL;
        }
    }
    /* Entry 8 is beyond NrPMPEntries == 8 and must read back hardwired 0 */
    if ((read_csr(pmpaddr8) != 0UL) || (read_csr(pmpcfg2) != 0UL)) {
        return 0x0F03UL;
    }

    /* WARL check on pmp0cfg: reserved R=0,W=1 (0x02), unsupported NA4 (0x10 for G=1),
     * and reserved bits [6:5] (0x60) must be rejected/masked.
     */
    write_csr(pmpcfg0, 0x00000072UL);
    if ((read_csr(pmpcfg0) & 0xFFUL) != 0x00UL) {
        return 0x0F04UL;
    }

    /* Unlocked TOR | R | W | X (0x0F) + reserved bits [6:5]=11 (0x6F -> 0x0F) */
    write_csr(pmpcfg0, 0x6F6F6F6FUL);
    if (read_csr(pmpcfg0) != 0x0F0F0F0FUL) {
        write_csr(pmpcfg0, 0UL);
        return 0x0F05UL;
    }
    write_csr(pmpcfg0,  0UL);
    write_csr(pmpaddr0, 0UL);
    write_csr(pmpaddr1, 0UL);
    write_csr(pmpaddr2, 0UL);
    write_csr(pmpaddr3, 0UL);
    write_csr(pmpaddr4, 0UL);
    write_csr(pmpaddr5, 0UL);

    /* 14b. Arm M-mode locked TOR read-only (L=1, A=TOR, R=1, W=0, X=0 -> 0x89)
     *      guard on g_pmp_guard_buf[0..3] using PMP entry 7 (and lower bound 6).
     */
    if (entry7_already_locked == 0U) {
        g_pmp_guard_buf[0] = 0x00008067UL; /* `ret` opcode */
        g_pmp_guard_buf[1] = 0xA55A1234UL;
        g_pmp_guard_buf[2] = 0x5AA54321UL;
        g_pmp_guard_buf[3] = 0xCAFEBABEUL;
        __asm__ volatile ("fence.i" ::: "memory");

        write_csr(pmpaddr6, lo_pmp);
        write_csr(pmpaddr7, hi_pmp);
        write_csr(pmpcfg1,  0x89000000UL); /* pmp7cfg = L | TOR | R */
    }

    /* Verify L=1 prevents modifying pmp7cfg, pmpaddr7, AND predecessor pmpaddr6 */
    write_csr(pmpcfg1,  0x00000000UL);
    write_csr(pmpaddr7, 0x00000000UL);
    write_csr(pmpaddr6, 0x00000000UL);
    if (((read_csr(pmpcfg1) >> 24U) != 0x89UL) ||
        (read_csr(pmpaddr6) != (lo_pmp & ~1UL)) ||
        (read_csr(pmpaddr7) != (hi_pmp & ~1UL))) {
        return 0x0F06UL;
    }

    /* Verify M-mode READ is permitted (R = 1) */
    if ((g_pmp_guard_buf[0] != 0x00008067UL) ||
        (g_pmp_guard_buf[1] != 0xA55A1234UL)) {
        return 0x0F07UL;
    }

    /* Verify M-mode STORE traps with ST_ACCESS_FAULT (mcause=7) + exact mtval */
    uint32_t flt_before = g_access_fault_count;
    g_last_exc_cause    = 0xFFFFFFFFUL;
    g_last_exc_tval     = 0U;
    g_expect_access_flt = 1U;
    g_pmp_guard_buf[1]  = 0xDEADBEEFUL;
    g_expect_access_flt = 0U;

    if ((g_access_fault_count != (flt_before + 1U)) ||
        (g_last_exc_cause != EXC_STORE_ACCESS_FAULT) ||
        (g_last_exc_tval  != (uintptr_t)&g_pmp_guard_buf[1]) ||
        (g_pmp_guard_buf[1] != 0xA55A1234UL)) {
        return 0x0F08UL;
    }

    /* Verify M-mode EXECUTE traps with INSTR_ACCESS_FAULT (mcause=1) + exact mtval */
    flt_before         = g_access_fault_count;
    g_last_exc_cause   = 0xFFFFFFFFUL;
    g_last_exc_tval    = 0U;
    g_expect_pmp_exec  = 1U;
    __asm__ volatile (
        "la   t0, 1f\n\t"
        "sw   t0, %[res_pc]\n\t"
        "mv   t1, %[target]\n\t"
        "jalr ra, t1, 0\n\t"
        ".balign 4\n"
        "1:\n\t"
        : [res_pc] "=m"(g_pmp_exec_resume_pc)
        : [target] "r"(lo_addr)
        : "ra", "t0", "t1", "memory"
    );
    g_expect_pmp_exec  = 0U;

    if ((g_access_fault_count != (flt_before + 1U)) ||
        (g_last_exc_cause != EXC_INSTR_ACCESS_FAULT) ||
        (g_last_exc_tval  != lo_addr)) {
        return 0x0F09UL;
    }

    g_selftest_report.pmp_entries_verified = 8U;
    g_selftest_report.pmp_fault_count      = g_access_fault_count;
    return 0U;
}

/* ============================================================================
 * Top-Level 15-Suite Architectural Self-Test Runner
 * ========================================================================== */
typedef uint32_t (*suite_fn_t)(void);

uint32_t CV32A65X_run_full_selftest(void)
{
    static const suite_fn_t suites[SELFTEST_NUM_SUITES] = {
        test_csr_id_and_hpm,
        test_rv32i_alu_and_shifts,
        test_branches_and_predictor,
        test_scoreboard_and_hazards,
        test_axi_lsu_and_store_buffer,
        test_zifencei,
        test_rv32c_and_zcb,
        test_rv32m_multiplier,
        test_rv32m_divider,
        test_rv32b_bitmanip,
        test_cvxif_coprocessor,
        test_exceptions_and_mtval,
        test_irq_controller_and_modes,
        test_clint_and_wfi,
        test_pmp_8entry_protection
    };

    volatile uint32_t *mailbox = (volatile uint32_t *)SELFTEST_MAILBOX_ADDR;

    g_ecall_count        = 0U;
    g_access_fault_count = 0U;
    g_illegal_count      = 0U;
    g_misaligned_count   = 0U;
    g_soft_irq_hits      = 0U;
    g_systick_irq_hits   = 0U;
    g_ext_irq_probe_hits = 0U;

    g_selftest_report.magic_status       = SELFTEST_MAGIC_RUNNING;
    g_selftest_report.overall_passed     = 0U;
    g_selftest_report.passed_mask        = 0U;
    g_selftest_report.failed_mask        = 0U;
    g_selftest_report.first_failure_code = 0U;
    mailbox[0] = SELFTEST_MAGIC_RUNNING;

    CV32A65X_write_mcountinhibit(0UL);
    uint64_t cyc_start = CV32A65X_read_mcycle();
    uint64_t ins_start = CV32A65X_read_minstret();

    for (uint32_t idx = 0U; idx < SELFTEST_NUM_SUITES; idx++) {
        uint32_t bit = (1UL << idx);
        uint32_t err = suites[idx]();
        if (err == 0U) {
            g_selftest_report.passed_mask |= bit;
        } else {
            g_selftest_report.failed_mask |= bit;
            if (g_selftest_report.first_failure_code == 0U) {
                g_selftest_report.first_failure_code = err;
            }
        }
    }

    g_selftest_report.total_cycles  = CV32A65X_read_mcycle()   - cyc_start;
    g_selftest_report.total_instret = CV32A65X_read_minstret() - ins_start;
    g_selftest_report.mtime_end     = CV32A65X_read_mtime();

    if ((g_selftest_report.failed_mask == 0U) &&
        (g_selftest_report.passed_mask == SELFTEST_ALL_MASK)) {
        g_selftest_report.overall_passed = 1U;
        g_selftest_report.magic_status   = SELFTEST_MAGIC_PASS;
    } else {
        g_selftest_report.overall_passed = 0U;
        g_selftest_report.magic_status   =
            SELFTEST_MAGIC_FAIL_BASE | (g_selftest_report.first_failure_code & 0xFFFFUL);
    }

    mailbox[0]  = g_selftest_report.magic_status;
    mailbox[1]  = g_selftest_report.overall_passed;
    mailbox[2]  = g_selftest_report.passed_mask;
    mailbox[3]  = g_selftest_report.failed_mask;
    mailbox[4]  = g_selftest_report.first_failure_code;
    mailbox[5]  = g_selftest_report.misa_val;
    mailbox[6]  = g_selftest_report.mvendorid_val;
    mailbox[7]  = g_selftest_report.marchid_val;
    mailbox[8]  = g_selftest_report.mtvec_val;
    mailbox[9]  = g_selftest_report.cvxif_copro_detected;
    mailbox[10] = g_selftest_report.bitmanip_ops_checked;
    mailbox[11] = g_selftest_report.zcb_ops_verified;
    mailbox[12] = g_selftest_report.irq_priority_order;
    mailbox[13] = (uint32_t)g_selftest_report.total_cycles;
    mailbox[14] = (uint32_t)g_selftest_report.total_instret;
    mailbox[15] = (uint32_t)g_selftest_report.mtime_end;

    return g_selftest_report.first_failure_code;
}
