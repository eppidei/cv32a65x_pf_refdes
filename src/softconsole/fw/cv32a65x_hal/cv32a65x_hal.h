/* Hardware Abstraction Layer (HAL) for OpenHW CVA6 (cv32a65x) on
 * PolarFire and PolarFire SoC FPGAs.
 *
 * Provides:
 *   1. Native CV32A65X APIs (256B-aligned vectored/direct mtvec, Machine
 *      External/Timer/Software interrupts, 64-bit CLINT mtime/mtimecmp/
 *      prescaler/msip, and mcycle/minstret/mhpmcounter3..8 CSR helpers).
 *   2. Source-level compatibility with miv_rv32_hal (MRV_* / MRV32_* macros
 *      and inline wrappers) so ext_repos/platform/hal and
 *      ext_repos/platform/drivers/fpga_ip/* compile unmodified.
 */
#ifndef CV32A65X_HAL_H
#define CV32A65X_HAL_H

#include <stdint.h>
#include "cv32a65x_regs.h"
#include "cv32a65x_assert.h"

#ifndef LEGACY_DIR_STRUCTURE
#include "fpga_design_config/fpga_design_config.h"
#else
#include "hw_platform.h"
#endif

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================================
 * CLINT Memory-Mapped Register Definitions (Default Base: 0x0200_0000)
 * ========================================================================== */
#ifndef CV32A65X_CLINT_BASE_ADDR
#define CV32A65X_CLINT_BASE_ADDR        0x02000000UL
#endif

#define PRCI_BASE                       CV32A65X_CLINT_BASE_ADDR

#define CLINT_MSIP_ADDR                 (CV32A65X_CLINT_BASE_ADDR + 0x0000UL)
#define CLINT_MTIMECMP_ADDR             (CV32A65X_CLINT_BASE_ADDR + 0x4000UL)
#define CLINT_MTIMECMPH_ADDR            (CV32A65X_CLINT_BASE_ADDR + 0x4004UL)
#define CLINT_MTIME_PRESCALER_ADDR      (CV32A65X_CLINT_BASE_ADDR + 0x5000UL)
#define CLINT_MTIME_ADDR                (CV32A65X_CLINT_BASE_ADDR + 0xBFF8UL)
#define CLINT_MTIMEH_ADDR               (CV32A65X_CLINT_BASE_ADDR + 0xBFFCUL)

#ifndef CV32A65X_NO_MSIP_REG
#define MSIP                            (*(volatile uint32_t *)CLINT_MSIP_ADDR)
#endif

#ifndef CV32A65X_EXT_TIMECMP
#define MTIMECMP                        (*(volatile uint32_t *)CLINT_MTIMECMP_ADDR)
#define MTIMECMPH                       (*(volatile uint32_t *)CLINT_MTIMECMPH_ADDR)
#endif

#ifndef CV32A65X_EXT_TIMER
#define MTIME_PRESCALER                 (*(volatile uint32_t *)CLINT_MTIME_PRESCALER_ADDR)
#define MTIME                           (*(volatile uint32_t *)CLINT_MTIME_ADDR)
#define MTIMEH                          (*(volatile uint32_t *)CLINT_MTIMEH_ADDR)
#endif

#define MTIME_DELTA                     5ULL
#define MIMPID                          read_csr(mimpid)

#define EXT_IRQ_KEEP_ENABLED            0U
#define EXT_IRQ_DISABLE                 1U

/* ============================================================================
 * Interrupt Enable Bit Masks (MIE / MIP CSR)
 * ========================================================================== */
typedef enum
{
    MIE_0_IRQn  = (1UL << 0U),
    MIE_1_IRQn  = (1UL << 1U),
    MIE_2_IRQn  = (1UL << 2U),
    MIE_3_IRQn  = (1UL << 3U),   /* Machine Software Interrupt (MSIE, +0x0C) */
    MIE_4_IRQn  = (1UL << 4U),
    MIE_5_IRQn  = (1UL << 5U),
    MIE_6_IRQn  = (1UL << 6U),
    MIE_7_IRQn  = (1UL << 7U),   /* Machine Timer Interrupt    (MTIE, +0x1C) */
    MIE_8_IRQn  = (1UL << 8U),
    MIE_9_IRQn  = (1UL << 9U),
    MIE_10_IRQn = (1UL << 10U),
    MIE_11_IRQn = (1UL << 11U)   /* Machine External Interrupt (MEIE, +0x2C) */
} MRV_LOCAL_IRQn_Type;

#define CV32A65X_SOFT_IRQn              MIE_3_IRQn
#define CV32A65X_TIMER_IRQn             MIE_7_IRQn
#define CV32A65X_EXT_IRQn               MIE_11_IRQn

/* Platform compatibility aliases */
#define MRV32_SOFT_IRQn                 MIE_3_IRQn
#define MRV32_TIMER_IRQn                MIE_7_IRQn
#define MRV32_EXT_IRQn                  MIE_11_IRQn

/* ============================================================================
 * Core Interrupt & Trap Control APIs
 * ========================================================================== */
static inline void CV32A65X_enable_interrupts(void)
{
    set_csr(mstatus, MSTATUS_MIE);
}

static inline void CV32A65X_disable_interrupts(void)
{
    clear_csr(mstatus, MSTATUS_MIE);
}

static inline void CV32A65X_enable_local_irq(uint32_t mask)
{
    set_csr(mie, mask);
}

static inline void CV32A65X_disable_local_irq(uint32_t mask)
{
    clear_csr(mie, mask);
}

static inline uint32_t CV32A65X_read_mtvec_base(void)
{
    uint32_t raw = (uint32_t)read_csr(mtvec);
    uint32_t mask = ((raw & 0x1UL) != 0UL)
                        ? CV32A65X_MTVEC_VECTOR_MASK
                        : CV32A65X_MTVEC_DIRECT_MASK;
    return raw & mask;
}

/* Note: CVA6 requires 256-byte alignment in Vectored mode (mode == 1) and
 * 4-byte alignment in Direct mode (mode == 0).
 */
static inline void CV32A65X_set_mtvec(uint32_t mtvec_base, uint32_t mode)
{
    uint32_t vmode = mode & 0x1UL;
    uint32_t mask  = (vmode != 0UL)
                         ? CV32A65X_MTVEC_VECTOR_MASK
                         : CV32A65X_MTVEC_DIRECT_MASK;
    ASSERT((mtvec_base & ~mask) == 0U);
    write_csr(mtvec, (mtvec_base & mask) | vmode);
}

static inline void MRV_enable_interrupts(void)          { CV32A65X_enable_interrupts(); }
static inline void MRV_disable_interrupts(void)         { CV32A65X_disable_interrupts(); }
static inline void MRV_enable_local_irq(uint32_t mask)  { CV32A65X_enable_local_irq(mask); }
static inline void MRV_disable_local_irq(uint32_t mask) { CV32A65X_disable_local_irq(mask); }
static inline uint32_t MRV_read_mtvec_base(void)        { return CV32A65X_read_mtvec_base(); }

static inline void MRV_set_mtvec_base(uint32_t mtvec_base)
{
    uint32_t cur_mode = ((uint32_t)read_csr(mtvec)) & 0x1UL;
    CV32A65X_set_mtvec(mtvec_base, cur_mode);
}

/* ============================================================================
 * CLINT Machine Timer (MTIME / MTIMECMP) & Software Interrupt (MSIP) APIs
 * ========================================================================== */
static inline uint64_t CV32A65X_read_mtime(void)
{
    uint32_t hi0, lo, hi1;
    do {
        hi0 = MTIMEH;
        lo  = MTIME;
        hi1 = MTIMEH;
    } while (hi0 != hi1);
    return (((uint64_t)hi1) << 32U) | (uint64_t)lo;
}

static inline uint64_t MRV_read_mtime(void)
{
    return CV32A65X_read_mtime();
}

static inline uint32_t CV32A65X_get_mtime_prescaler(void)
{
    return MTIME_PRESCALER;
}

static inline void CV32A65X_set_mtime_prescaler(uint32_t prescaler)
{
    MTIME_PRESCALER = (prescaler == 0U) ? 1U : prescaler;
}

static inline void CV32A65X_raise_soft_irq(void)
{
    set_csr(mie, MIP_MSIP);
#ifndef CV32A65X_NO_MSIP_REG
    MSIP = 1U;
#endif
}

static inline void CV32A65X_clear_soft_irq(void)
{
#ifndef CV32A65X_NO_MSIP_REG
    MSIP = 0U;
#endif
}

static inline void MRV_raise_soft_irq(void) { CV32A65X_raise_soft_irq(); }
static inline void MRV_clear_soft_irq(void) { CV32A65X_clear_soft_irq(); }

static inline void CV32A65X_delay_cycles(uint64_t cycles)
{
    uint64_t start = CV32A65X_read_mcycle();
    while ((CV32A65X_read_mcycle() - start) < cycles) {
        __asm__ volatile ("nop");
    }
}

uint32_t CV32A65X_systick_config(uint64_t ticks);
uint32_t MRV_systick_config(uint64_t ticks);
void CV32A65X_systick_stop(void);
static inline void MRV_systick_stop(void) { CV32A65X_systick_stop(); }
void CV32A65X_write_mtimecmp(uint64_t cmp_val);

/* ============================================================================
 * Weakly-Linked Trap & Interrupt Handler Prototypes
 * ========================================================================== */
uintptr_t Exception_Handler(uintptr_t mcause, uintptr_t mepc, uintptr_t mtval);
void Software_IRQHandler(void);
void SysTick_Handler(void);
void External_IRQHandler(void);
void Reserved_IRQHandler(void);

#ifdef __cplusplus
}
#endif

#endif /* CV32A65X_HAL_H */
