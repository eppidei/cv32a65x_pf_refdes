/* Step-by-Step Hardware Verification of:
 *   Suite A: Direct AXI4-to-APB3 Bridge + CoreAPB3 + Control Registers +
 *            1-Wait-State Dual-Port RAM1K20 Fabric LSRAM Access +
 *            Non-Idempotent MMIO Store->Load Ordering (NrNonIdempotentRules=2)
 *   Suite B: All 17 Fabric Interrupt Channels ([15:0] + [16]) Aggregated onto
 *            CVA6 MEIP (irq_i[0], mcause = 0x8000_000B), 17-Way Simultaneous
 *            Priority Claim Arbitration (IRQ_CLAIM_TOP: 16 -> 15 -> ... -> 0),
 *            and Periodic Timer Autonomous Fabric-LSRAM Frame Producer Verified
 *            Inside CPU ISRs with WFI Wakeup.
 */
#pragma GCC optimize ("Os")

#include "cv32a65x_fabric_periph_test.h"
#include "cv32a65x_selftest.h"
#include "hal/hal.h"
#include "cv32a65x_hal/cv32a65x_hal.h"

volatile cv32a65x_fabric_test_report_t g_fabric_test_report;

#define FAB_REG32(off) \
    (*(volatile uint32_t *)(CV32A65X_FAB_PERIPH_BASE_ADDR + (off)))

#define FAB_LSRAM_WORD(idx) \
    (*(volatile uint32_t *)(CV32A65X_FAB_PERIPH_BASE_ADDR + FAB_LSRAM_OFFSET + ((uint32_t)(idx) << 2U)))

#define PERIPH_ALL_16_ROT_MASK          0x0000FFFFUL
#define PERIPH_ALL_17_FAB_MASK          0x0001FFFFUL

/* Galois LFSR parameters matching cv32a65x_fab_irq_lsram_periph.v */
#define FAB_LFSR_INIT_SEED              0xACE1A600UL
#define FAB_LFSR_POLY_TAPS              0x80200003UL

#define FAB_ISR_MODE_INDIVIDUAL         0U
#define FAB_ISR_MODE_PRIORITY           1U
#define FAB_ISR_MODE_TIMELY_LSRAM       2U

static volatile uint32_t g_fab_isr_mode             = FAB_ISR_MODE_INDIVIDUAL;
static volatile uint32_t g_fab_indiv_hit_mask       = 0U;
static volatile uint32_t g_fab_mcause_ok_mask       = 0U;
static volatile uint32_t g_fab_mcause_err_cnt       = 0U;
static volatile uint32_t g_fab_total_irqs           = 0U;
static volatile uint32_t g_fab_prio_count           = 0U;
static volatile uint8_t  g_fab_prio_order[20];

static volatile uint32_t g_fab_tmr_expected_seq     = 0U;
static volatile uint32_t g_fab_tmr_expected_lfsr    = FAB_LFSR_INIT_SEED;
static volatile uint32_t g_fab_tmr_prev_timestamp   = 0U;
static volatile uint32_t g_fab_tmr_last_delta_cyc   = 0U;
static volatile uint32_t g_fab_tmr_frames_ok        = 0U;
static volatile uint32_t g_fab_tmr_frame_errs       = 0U;
static volatile uint32_t g_fab_tmr_rot_irq_mask     = 0U;

static uint32_t fab_lfsr_step(uint32_t cur)
{
    uint32_t s = (cur == 0U) ? FAB_LFSR_INIT_SEED : cur;
    return ((s & 1UL) != 0UL) ? ((s >> 1U) ^ FAB_LFSR_POLY_TAPS) : (s >> 1U);
}

/* Strong override of CVA6 Machine External Interrupt (MEIP, mcause = 0x8000000B) */
void External_IRQHandler(void)
{
    if (g_selftest_ext_irq_probe != 0U) {
        CV32A65X_selftest_on_ext_irq_probe();
        return;
    }

    uint32_t claim = FAB_REG32(FAB_REG_IRQ_CLAIM_TOP);
    if ((claim & FAB_CLAIM_ANY_ACTIVE) == 0UL) {
        return;
    }

    uint32_t line_idx = (claim >> FAB_CLAIM_TOP_ID_SHIFT) & FAB_CLAIM_TOP_ID_MASK;
    uint32_t bit      = (1UL << line_idx);
    uint32_t mc       = (uint32_t)read_csr(mcause);

    if (mc == (MCAUSE_INT | IRQ_M_EXT)) {
        g_fab_mcause_ok_mask |= bit;
    } else {
        g_fab_mcause_err_cnt++;
    }

    if (line_idx < 17U) {
        g_fabric_test_report.per_line_irq_hits[line_idx]++;
    }
    g_fab_total_irqs++;

    if (g_fab_isr_mode == FAB_ISR_MODE_INDIVIDUAL) {
        g_fab_indiv_hit_mask |= bit;
        FAB_REG32(FAB_REG_IRQ_CLEAR) = bit;
        return;
    }

    if (g_fab_isr_mode == FAB_ISR_MODE_PRIORITY) {
        uint32_t idx = g_fab_prio_count;
        if (idx < sizeof(g_fab_prio_order)) {
            g_fab_prio_order[idx] = (uint8_t)line_idx;
        }
        g_fab_prio_count = idx + 1U;
        /* Clear ONLY the highest-priority claimed channel so CVA6 re-enters
         * External_IRQHandler for each remaining pending channel in priority order!
         */
        FAB_REG32(FAB_REG_IRQ_CLEAR) = bit;
        return;
    }

    /* FAB_ISR_MODE_TIMELY_LSRAM: verify autonomous 4-word RAM1K20 frame */
    uint32_t prod_seq  = FAB_REG32(FAB_REG_PRODUCER_SEQ);
    uint32_t frame_idx = FAB_REG32(FAB_REG_LAST_FRAME_IDX) & 0x3FUL;
    uint32_t base_word = frame_idx << 2U;

    uint32_t w0 = FAB_LSRAM_WORD(base_word + 0U);
    uint32_t w1 = FAB_LSRAM_WORD(base_word + 1U);
    uint32_t w2 = FAB_LSRAM_WORD(base_word + 2U);
    uint32_t w3 = FAB_LSRAM_WORD(base_word + 3U);

    uint32_t exp_seq  = g_fab_tmr_expected_seq;
    uint32_t exp_slot = exp_seq & 0x3FUL;
    uint32_t exp_w0   = 0xF00D0000UL | (exp_seq & 0xFFFFUL);
    uint32_t exp_w2   = g_fab_tmr_expected_lfsr;
    uint32_t exp_w3   = exp_w0 ^ w1 ^ exp_w2 ^ exp_slot;

    if ((prod_seq != (exp_seq + 1U)) ||
        (frame_idx != exp_slot)      ||
        (w0 != exp_w0)               ||
        (w2 != exp_w2)               ||
        (w3 != exp_w3)               ||
        (line_idx != (exp_seq & 0xFUL))) {
        g_fab_tmr_frame_errs++;
    } else {
        if (exp_seq > 0U) {
            uint32_t delta = w1 - g_fab_tmr_prev_timestamp;
            if ((delta < 2000UL) || (delta > 8000UL)) {
                g_fab_tmr_frame_errs++;
            } else {
                g_fab_tmr_last_delta_cyc = delta;
            }
        }
        g_fab_tmr_prev_timestamp = w1;
        g_fab_tmr_rot_irq_mask  |= bit;
        g_fab_tmr_frames_ok++;
    }

    g_fab_tmr_expected_seq  = exp_seq + 1U;
    g_fab_tmr_expected_lfsr = fab_lfsr_step(exp_w2);

    if ((exp_seq + 1U) >= 32U) {
        FAB_REG32(FAB_REG_TMR_CTRL) = 0U;
    }
    FAB_REG32(FAB_REG_IRQ_CLEAR) = bit;
}

/* ============================================================================
 * Step-by-Step Suite A: AXI4-to-APB3 Bridge, CoreAPB3 & 1 KB RAM1K20 R/W Test
 * ========================================================================== */
uint32_t CV32A65X_run_apb_bridge_suite(void)
{
    g_fabric_test_report.apb_suite_passed        = 0U;
    g_fabric_test_report.apb_scratch_patterns_ok = 0U;
    g_fabric_test_report.apb_lsram_words_ok      = 0U;

    uint32_t id_val = FAB_REG32(FAB_REG_ID_VERSION);
    g_fabric_test_report.id_version_read = id_val;
    if (id_val != FAB_PERIPH_ID_EXPECTED) {
        g_fabric_test_report.periph_present = 0U;
        return 0xA001UL;
    }
    g_fabric_test_report.periph_present = 1U;

    FAB_REG32(FAB_REG_TMR_CTRL) = FAB_TMR_CTRL_SOFT_RST;

    uint32_t stats_before = FAB_REG32(FAB_REG_APB_STATS);
    uint16_t wr0 = (uint16_t)(stats_before & 0xFFFFUL);
    uint16_t rd0 = (uint16_t)(stats_before >> 16U);

    volatile uint32_t main_lsram_mirror[4] = {
        0x12345678UL, 0x9ABCDEF0UL, 0x0FEDCBA9UL, 0x87654321UL
    };
    uint32_t scratch_ok = 0U;

    for (uint32_t b = 0U; b < 34U; b++) {
        uint32_t p0 = (b < 32U)  ? (1UL << b) :
                      (b == 32U) ? 0x55555555UL : 0xAAAAAAAAUL;
        uint32_t p1 = ~p0 ^ (0x13579BDFUL + (b * 0x01010101UL));

        main_lsram_mirror[b & 3U] = p0 ^ p1;
        FAB_REG32(FAB_REG_SCRATCH0) = p0;
        FAB_REG32(FAB_REG_SCRATCH1) = p1;

        uint32_t r0  = FAB_REG32(FAB_REG_SCRATCH0);
        uint32_t r1  = FAB_REG32(FAB_REG_SCRATCH1);
        uint32_t rx  = FAB_REG32(FAB_REG_SCRATCH_XOR);
        uint32_t exp = (~p0) ^ p1;

        if ((r0 != p0) || (r1 != p1) || (rx != exp) ||
            (main_lsram_mirror[b & 3U] != (p0 ^ p1))) {
            return 0xA002UL;
        }
        scratch_ok += 2U;
    }
    g_fabric_test_report.apb_scratch_patterns_ok = scratch_ok;

    *(volatile uint32_t *)CV32A65X_FAB_UNPOP_SLOT8_ADDR = 0xCAFEBABEUL;
    uint32_t unpop_rd = *(volatile uint32_t *)CV32A65X_FAB_UNPOP_SLOT8_ADDR;
    if (unpop_rd != 0x00000000UL) {
        return 0xA003UL;
    }

    uint32_t fc0 = FAB_REG32(FAB_REG_FREE_CYCLE_LO);
    uint32_t fc1 = FAB_REG32(FAB_REG_FREE_CYCLE_LO);
    if (fc1 <= fc0) {
        return 0xA004UL;
    }

    for (uint32_t i = 0U; i < FAB_LSRAM_WORDS; i++) {
        uint32_t pat = 0xA6000000UL ^ (i * 0x01040911UL) ^ (i << 16U);
        FAB_LSRAM_WORD(i) = pat;
    }

    uint32_t words_ok = 0U;
    for (uint32_t i = 0U; i < FAB_LSRAM_WORDS; i++) {
        uint32_t exp = 0xA6000000UL ^ (i * 0x01040911UL) ^ (i << 16U);
        uint32_t got = FAB_LSRAM_WORD(i);
        if (got != exp) {
            return 0xA100UL | (i & 0xFFUL);
        }
        words_ok++;
    }
    g_fabric_test_report.apb_lsram_words_ok = words_ok;

    uint32_t stats_after = FAB_REG32(FAB_REG_APB_STATS);
    uint16_t wr1 = (uint16_t)(stats_after & 0xFFFFUL);
    uint16_t rd1 = (uint16_t)(stats_after >> 16U);
    uint16_t d_wr = (uint16_t)(wr1 - wr0);
    uint16_t d_rd = (uint16_t)(rd1 - rd0);

    g_fabric_test_report.apb_hw_write_count = (uint32_t)wr1;
    g_fabric_test_report.apb_hw_read_count  = (uint32_t)rd1;

    if ((d_wr < 324U) || (d_rd < 360U)) {
        return 0xA005UL;
    }

    g_fabric_test_report.apb_suite_passed = 1U;
    return 0U;
}

/* ============================================================================
 * Step-by-Step Suite B: 17 Fabric IRQs via MEIP, Priority Claim & Timely LSRAM
 * ========================================================================== */
uint32_t CV32A65X_run_fabric_17irq_lsram_suite(void)
{
    g_fabric_test_report.irq_lsram_suite_passed    = 0U;
    g_fabric_test_report.individual_irq_hit_mask   = 0U;
    g_fabric_test_report.mcause_verified_mask      = 0U;
    g_fabric_test_report.simultaneous_prio_ok      = 0U;
    g_fabric_test_report.prio_first4_order         = 0U;
    g_fabric_test_report.prio_last4_order          = 0U;
    g_fabric_test_report.timer_frames_verified     = 0U;
    g_fabric_test_report.timer_rotating_irq_mask   = 0U;
    g_fabric_test_report.timer_frame_errors        = 0U;
    g_fabric_test_report.last_timer_tick_delta_cyc = 0U;
    for (uint32_t i = 0U; i < 17U; i++) {
        g_fabric_test_report.per_line_irq_hits[i]  = 0U;
        g_fabric_test_report.prio_service_order[i] = 0xFFU;
    }

    if (FAB_REG32(FAB_REG_ID_VERSION) != FAB_PERIPH_ID_EXPECTED) {
        return 0xB001UL;
    }

    g_selftest_ext_irq_probe = 0U;
    CV32A65X_disable_interrupts();
    CV32A65X_systick_stop();
    CV32A65X_clear_soft_irq();
    CV32A65X_set_mtvec(CV32A65X_read_mtvec_base(), CV32A65X_MTVEC_MODE_VECTOR);

    FAB_REG32(FAB_REG_TMR_CTRL)  = FAB_TMR_CTRL_SOFT_RST;
    FAB_REG32(FAB_REG_IRQ_CLEAR) = PERIPH_ALL_17_FAB_MASK;
    g_fab_total_irqs             = 0U;
    g_fab_mcause_ok_mask         = 0U;
    g_fab_mcause_err_cnt         = 0U;

    /* B1. Stimulate all 17 fabric IRQ channels (0..16) individually via MEIP */
    g_fab_isr_mode       = FAB_ISR_MODE_INDIVIDUAL;
    g_fab_indiv_hit_mask = 0U;

    FAB_REG32(FAB_REG_IRQ_ENABLE) = PERIPH_ALL_17_FAB_MASK;
    CV32A65X_enable_local_irq(CV32A65X_EXT_IRQn);
    CV32A65X_enable_interrupts();

    for (uint32_t line = 0U; line < 17U; line++) {
        uint32_t bit = (1UL << line);
        uint32_t prev_total = g_fab_total_irqs;

        FAB_REG32(FAB_REG_IRQ_FORCE_SET) = bit;

        uint64_t t0 = CV32A65X_read_mcycle();
        while ((g_fab_indiv_hit_mask & bit) == 0UL) {
            if ((CV32A65X_read_mcycle() - t0) > 20000ULL) {
                CV32A65X_disable_interrupts();
                CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn);
                FAB_REG32(FAB_REG_IRQ_ENABLE) = 0U;
                return 0xB100UL | line;
            }
        }

        if ((g_fab_total_irqs != (prev_total + 1U)) ||
            (FAB_REG32(FAB_REG_IRQ_PENDING) != 0UL)) {
            CV32A65X_disable_interrupts();
            CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn);
            FAB_REG32(FAB_REG_IRQ_ENABLE) = 0U;
            return 0xB120UL | line;
        }
    }

    CV32A65X_disable_interrupts();
    g_fabric_test_report.individual_irq_hit_mask = g_fab_indiv_hit_mask;
    if (g_fab_indiv_hit_mask != PERIPH_ALL_17_FAB_MASK) {
        CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn);
        FAB_REG32(FAB_REG_IRQ_ENABLE) = 0U;
        return 0xB002UL;
    }

    /* B2. Simultaneous 17-Channel Assertion & Priority Claim Order (16 -> 15 -> ... -> 0) */
    g_fab_isr_mode   = FAB_ISR_MODE_PRIORITY;
    g_fab_prio_count = 0U;
    for (uint32_t i = 0U; i < sizeof(g_fab_prio_order); i++) {
        g_fab_prio_order[i] = 0xFFU;
    }

    FAB_REG32(FAB_REG_IRQ_FORCE_SET) = PERIPH_ALL_17_FAB_MASK;
    CV32A65X_delay_cycles(24ULL);

    if (((uint32_t)read_csr(mip) & MIP_MEIP) == 0UL) {
        FAB_REG32(FAB_REG_IRQ_CLEAR)  = PERIPH_ALL_17_FAB_MASK;
        FAB_REG32(FAB_REG_IRQ_ENABLE) = 0U;
        CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn);
        return 0xB003UL;
    }

    CV32A65X_enable_interrupts();
    uint64_t p_guard = CV32A65X_read_mcycle();
    while (g_fab_prio_count < 17U) {
        if ((CV32A65X_read_mcycle() - p_guard) > 60000ULL) {
            CV32A65X_disable_interrupts();
            FAB_REG32(FAB_REG_IRQ_CLEAR)  = PERIPH_ALL_17_FAB_MASK;
            FAB_REG32(FAB_REG_IRQ_ENABLE) = 0U;
            CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn);
            return 0xB004UL;
        }
    }
    CV32A65X_disable_interrupts();

    g_fabric_test_report.prio_first4_order =
        ((uint32_t)g_fab_prio_order[0] << 24U) |
        ((uint32_t)g_fab_prio_order[1] << 16U) |
        ((uint32_t)g_fab_prio_order[2] <<  8U) |
        ((uint32_t)g_fab_prio_order[3]);

    g_fabric_test_report.prio_last4_order =
        ((uint32_t)g_fab_prio_order[13] << 24U) |
        ((uint32_t)g_fab_prio_order[14] << 16U) |
        ((uint32_t)g_fab_prio_order[15] <<  8U) |
        ((uint32_t)g_fab_prio_order[16]);

    for (uint32_t k = 0U; k < 17U; k++) {
        g_fabric_test_report.prio_service_order[k] = g_fab_prio_order[k];
        if (g_fab_prio_order[k] != (uint8_t)(16U - k)) {
            FAB_REG32(FAB_REG_IRQ_ENABLE) = 0U;
            CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn);
            return 0xB200UL | k;
        }
    }
    g_fabric_test_report.simultaneous_prio_ok = 1U;

    /* B3. Periodic Timer + Autonomous Timely Dual-Port RAM1K20 Producer (32 Frames) */
    FAB_REG32(FAB_REG_TMR_CTRL) = FAB_TMR_CTRL_SOFT_RST;
    for (uint32_t w = 0U; w < 128U; w++) {
        FAB_LSRAM_WORD(w) = 0xDEADBEEFUL;
    }

    g_fab_isr_mode            = FAB_ISR_MODE_TIMELY_LSRAM;
    g_fab_tmr_expected_seq    = 0U;
    g_fab_tmr_expected_lfsr   = FAB_LFSR_INIT_SEED;
    g_fab_tmr_prev_timestamp  = 0U;
    g_fab_tmr_last_delta_cyc  = 0U;
    g_fab_tmr_frames_ok       = 0U;
    g_fab_tmr_frame_errs      = 0U;
    g_fab_tmr_rot_irq_mask    = 0U;

    FAB_REG32(FAB_REG_TMR_PERIOD) = 4000UL;
    FAB_REG32(FAB_REG_IRQ_ENABLE) = PERIPH_ALL_16_ROT_MASK;

    CV32A65X_enable_local_irq(CV32A65X_EXT_IRQn);
    CV32A65X_enable_interrupts();

    FAB_REG32(FAB_REG_TMR_CTRL) =
        FAB_TMR_CTRL_EN | FAB_TMR_CTRL_AUTO_LSRAM_EN | FAB_TMR_CTRL_ROTATE_IRQ_EN;

    uint64_t tmr_guard = CV32A65X_read_mcycle();
    for (;;) {
        CV32A65X_disable_interrupts();
        if ((g_fab_tmr_expected_seq >= 32U) ||
            ((CV32A65X_read_mcycle() - tmr_guard) > 1000000ULL)) {
            break;
        }
        __asm__ volatile ("wfi" ::: "memory");
        CV32A65X_enable_interrupts();
    }

    FAB_REG32(FAB_REG_TMR_CTRL)   = 0U;
    FAB_REG32(FAB_REG_IRQ_ENABLE) = 0U;
    FAB_REG32(FAB_REG_IRQ_CLEAR)  = PERIPH_ALL_17_FAB_MASK;
    CV32A65X_disable_local_irq(CV32A65X_EXT_IRQn);

    g_fabric_test_report.mcause_verified_mask      = g_fab_mcause_ok_mask;
    g_fabric_test_report.timer_frames_verified     = g_fab_tmr_frames_ok;
    g_fabric_test_report.timer_rotating_irq_mask   = g_fab_tmr_rot_irq_mask;
    g_fabric_test_report.timer_frame_errors        = g_fab_tmr_frame_errs;
    g_fabric_test_report.last_timer_tick_delta_cyc = g_fab_tmr_last_delta_cyc;
    g_fabric_test_report.total_fabric_irqs_handled = g_fab_total_irqs;

    if ((g_fab_mcause_err_cnt != 0U)                     ||
        (g_fab_mcause_ok_mask != PERIPH_ALL_17_FAB_MASK) ||
        (g_fab_tmr_frame_errs != 0U)                     ||
        (g_fab_tmr_frames_ok < 32U)                      ||
        (g_fab_tmr_rot_irq_mask != PERIPH_ALL_16_ROT_MASK)) {
        return 0xB300UL;
    }

    for (uint32_t i = 0U; i < 16U; i++) {
        if (g_fabric_test_report.per_line_irq_hits[i] != 4U) {
            return 0xB400UL | i;
        }
    }
    if (g_fabric_test_report.per_line_irq_hits[16] != 2U) {
        return 0xB410UL;
    }

    g_fabric_test_report.irq_lsram_suite_passed = 1U;
    return 0U;
}

uint32_t CV32A65X_run_fabric_periph_tests(void)
{
    g_fabric_test_report.magic_status       = FAB_TEST_MAGIC_RUNNING;
    g_fabric_test_report.overall_passed     = 0U;
    g_fabric_test_report.passed_mask        = 0U;
    g_fabric_test_report.failed_mask        = 0U;
    g_fabric_test_report.first_failure_code = 0U;

    uint32_t err_a = CV32A65X_run_apb_bridge_suite();
    if (err_a == 0xA001UL) {
        g_fabric_test_report.magic_status       = FAB_TEST_MAGIC_NOT_PRESENT;
        g_fabric_test_report.first_failure_code = err_a;
        return err_a;
    }
    if (err_a == 0U) {
        g_fabric_test_report.passed_mask |= FAB_SUITE_BIT_APB_BRIDGE;
    } else {
        g_fabric_test_report.failed_mask |= FAB_SUITE_BIT_APB_BRIDGE;
        g_fabric_test_report.first_failure_code = err_a;
    }

    uint32_t err_b = CV32A65X_run_fabric_17irq_lsram_suite();
    if (err_b == 0U) {
        g_fabric_test_report.passed_mask |= FAB_SUITE_BIT_17IRQ_TIMELY_LSRAM;
    } else {
        g_fabric_test_report.failed_mask |= FAB_SUITE_BIT_17IRQ_TIMELY_LSRAM;
        if (g_fabric_test_report.first_failure_code == 0U) {
            g_fabric_test_report.first_failure_code = err_b;
        }
    }

    if ((g_fabric_test_report.failed_mask == 0U) &&
        (g_fabric_test_report.passed_mask == FAB_SUITE_ALL_MASK)) {
        g_fabric_test_report.overall_passed = 1U;
        g_fabric_test_report.magic_status   = FAB_TEST_MAGIC_PASS;
    } else {
        g_fabric_test_report.overall_passed = 0U;
        g_fabric_test_report.magic_status   =
            FAB_TEST_MAGIC_FAIL_BASE | (g_fabric_test_report.first_failure_code & 0xFFFFUL);
    }

    return g_fabric_test_report.first_failure_code;
}
