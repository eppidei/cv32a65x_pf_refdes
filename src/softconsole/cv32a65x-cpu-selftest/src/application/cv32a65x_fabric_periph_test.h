/* Step-by-Step Verification Suites for the Fabric AXI4-to-APB3 Bridge,
 * CoreAPB3 Subsystem, 17-Channel Programmable Fabric Interrupt Controller
 * Aggregated onto CVA6 MEIP (irq_i[0], mcause = 0x8000_000B), and Periodic
 * Timer Autonomous Dual-Port RAM1K20 LSRAM Producer (cv32a65x_fab_irq_lsram_periph
 * @ 0x7700_0000, CoreAPB3 Slot 7).
 */
#ifndef CV32A65X_FABRIC_PERIPH_TEST_H
#define CV32A65X_FABRIC_PERIPH_TEST_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef CV32A65X_FAB_PERIPH_BASE_ADDR
#define CV32A65X_FAB_PERIPH_BASE_ADDR       0x77000000UL
#endif

#define CV32A65X_FAB_UNPOP_SLOT8_ADDR       0x78000000UL

/* APB3 Peripheral Register Offsets (Base 0x7700_0000) */
#define FAB_REG_ID_VERSION                  0x000UL
#define FAB_REG_SCRATCH0                    0x004UL
#define FAB_REG_SCRATCH1                    0x008UL
#define FAB_REG_SCRATCH_XOR                 0x00CUL
#define FAB_REG_IRQ_ENABLE                  0x010UL
#define FAB_REG_IRQ_PENDING                 0x014UL
#define FAB_REG_IRQ_FORCE_SET               0x018UL
#define FAB_REG_IRQ_CLEAR                   0x01CUL
#define FAB_REG_TMR_CTRL                    0x020UL
#define FAB_REG_TMR_PERIOD                  0x024UL
#define FAB_REG_TMR_COUNT                   0x028UL
#define FAB_REG_PRODUCER_SEQ                0x02CUL
#define FAB_REG_LAST_FRAME_IDX              0x030UL
#define FAB_REG_FREE_CYCLE_LO               0x034UL
#define FAB_REG_APB_STATS                   0x038UL
#define FAB_REG_IRQ_CLAIM_TOP               0x03CUL
#define FAB_LSRAM_OFFSET                    0x400UL
#define FAB_LSRAM_WORDS                     256U
#define FAB_LSRAM_FRAMES                    64U

#define FAB_PERIPH_ID_EXPECTED              0xFAB1A650UL

/* TMR_CTRL Bit Definitions */
#define FAB_TMR_CTRL_EN                     (1UL << 0U)
#define FAB_TMR_CTRL_AUTO_LSRAM_EN          (1UL << 1U)
#define FAB_TMR_CTRL_ROTATE_IRQ_EN          (1UL << 2U)
#define FAB_TMR_CTRL_ONESHOT_EN             (1UL << 3U)
#define FAB_TMR_CTRL_SOFT_RST               (1UL << 31U)

/* IRQ_CLAIM_TOP Bit Definitions */
#define FAB_CLAIM_ANY_ACTIVE                (1UL << 31U)
#define FAB_CLAIM_TOP_ID_SHIFT              24U
#define FAB_CLAIM_TOP_ID_MASK               0x1FUL

/* Report Magic Status Values */
#define FAB_TEST_MAGIC_RUNNING              0xFAB10001UL
#define FAB_TEST_MAGIC_PASS                 0xFAB10000UL
#define FAB_TEST_MAGIC_NOT_PRESENT          0xFAB00000UL
#define FAB_TEST_MAGIC_FAIL_BASE            0xFABE0000UL

/* Suite Bitmasks */
#define FAB_SUITE_BIT_APB_BRIDGE            (1UL << 0U) /* Step-by-Step Suite A */
#define FAB_SUITE_BIT_17IRQ_TIMELY_LSRAM    (1UL << 1U) /* Step-by-Step Suite B */
#define FAB_SUITE_ALL_MASK                  0x00000003UL

typedef struct
{
    uint32_t magic_status;              /* 0xFAB10000 = PASS, 0xFABExxxx = FAIL */
    uint32_t periph_present;            /* 1 if ID_VERSION == 0xFAB1A650 */
    uint32_t id_version_read;           /* Observed ID_VERSION @ 0x7700_0000 */
    uint32_t overall_passed;            /* 1 if both Suite A & Suite B passed */
    uint32_t passed_mask;               /* Expect 0x3 (Suite A | Suite B) */
    uint32_t failed_mask;               /* Expect 0x0 */
    uint32_t first_failure_code;        /* 0 = none; 0xAxxx = Suite A, 0xBxxx = Suite B */

    /* Step-by-Step Suite A: AXI4-to-APB3 Control & RAM1K20 R/W Results */
    uint32_t apb_suite_passed;          /* 1 = Suite A passed */
    uint32_t apb_scratch_patterns_ok;   /* Expect 68 control-register patterns */
    uint32_t apb_lsram_words_ok;        /* Expect 256 1-wait-state RAM1K20 words */
    uint32_t apb_hw_write_count;        /* Hardware APB write counter snapshot */
    uint32_t apb_hw_read_count;         /* Hardware APB read counter snapshot */

    /* Step-by-Step Suite B: 17 Fabric IRQs via MEIP + Priority + Timely LSRAM */
    uint32_t irq_lsram_suite_passed;    /* 1 = Suite B passed */
    uint32_t individual_irq_hit_mask;   /* Expect 0x0001FFFF (all 17 channels) */
    uint32_t mcause_verified_mask;      /* Expect 0x0001FFFF (MEIP 0x8000000B) */
    uint32_t simultaneous_prio_ok;      /* 1 if claimed 16 -> 15 -> ... -> 0 */
    uint32_t prio_first4_order;         /* Expect 0x100F0E0D (ch 16, 15, 14, 13) */
    uint32_t prio_last4_order;          /* Expect 0x03020100 (ch 3, 2, 1, 0) */
    uint32_t timer_frames_verified;     /* Expect 32 timely LSRAM frames verified */
    uint32_t timer_rotating_irq_mask;   /* Expect 0x0000FFFF (all 16 rotating ch) */
    uint32_t timer_frame_errors;        /* Expect 0 */
    uint32_t last_timer_tick_delta_cyc; /* Observed PCLK cycles between ticks */
    uint32_t total_fabric_irqs_handled; /* Expect 17 + 17 + 32 = 66 fabric IRQs */
    uint16_t per_line_irq_hits[17];     /* Expect [0..15]=4 each, [16]=2 */
    uint8_t  prio_service_order[17];    /* Expect {16,15,14,...,1,0} */
} cv32a65x_fabric_test_report_t;

extern volatile cv32a65x_fabric_test_report_t g_fabric_test_report;

uint32_t CV32A65X_run_apb_bridge_suite(void);
uint32_t CV32A65X_run_fabric_17irq_lsram_suite(void);
uint32_t CV32A65X_run_fabric_periph_tests(void);

#ifdef __cplusplus
}
#endif

#endif /* CV32A65X_FABRIC_PERIPH_TEST_H */
