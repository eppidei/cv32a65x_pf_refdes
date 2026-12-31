/* CV32A65X Machine Timer (SysTick), Software IRQ, and Trap Dispatchers. */
#include "cv32a65x_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

#define HAL_OK      0U
#define HAL_ERR     1U
#define MASK_32BIT  0xFFFFFFFFULL

/* Glitch-free 64-bit MTIMECMP write sequence per RISC-V Privileged Spec */
#ifndef CV32A65X_EXT_TIMECMP
#define WRITE_MTIMECMP(val64) \
    do { \
        MTIMECMPH = 0xFFFFFFFFU; \
        MTIMECMP  = (uint32_t)((val64) & MASK_32BIT); \
        MTIMECMPH = (uint32_t)(((val64) >> 32U) & MASK_32BIT); \
    } while (0)
#else
#define WRITE_MTIMECMP(val64) ((void)(val64))
#endif

static uint64_t g_systick_increment = 0ULL;
static uint64_t g_systick_cmp_value = 0ULL;

uint32_t CV32A65X_systick_config(uint64_t ticks)
{
#ifndef CV32A65X_EXT_TIMER
    uint32_t prescaler = MTIME_PRESCALER;
    if (prescaler == 0U) {
        prescaler = 1U;
    }
#else
    const uint32_t prescaler = 1U;
#endif

    g_systick_increment = ticks / (uint64_t)prescaler;
    if (g_systick_increment == 0ULL) {
        return HAL_ERR;
    }

    g_systick_cmp_value = CV32A65X_read_mtime() + g_systick_increment;
    WRITE_MTIMECMP(g_systick_cmp_value);
    set_csr(mie, MIP_MTIP);
    CV32A65X_enable_interrupts();
    return HAL_OK;
}

uint32_t MRV_systick_config(uint64_t ticks)
{
    return CV32A65X_systick_config(ticks);
}

void CV32A65X_write_mtimecmp(uint64_t cmp_val)
{
    WRITE_MTIMECMP(cmp_val);
}

void CV32A65X_systick_stop(void)
{
    clear_csr(mie, MIP_MTIP);
    g_systick_increment = 0ULL;
    WRITE_MTIMECMP(0xFFFFFFFFFFFFFFFFULL);
}

void handle_m_timer_interrupt(void)
{
    clear_csr(mie, MIP_MTIP);

    if (g_systick_increment > 0ULL) {
        uint64_t now = CV32A65X_read_mtime();
        do {
            g_systick_cmp_value += g_systick_increment;
        } while (g_systick_cmp_value < (now + MTIME_DELTA));
        WRITE_MTIMECMP(g_systick_cmp_value);
    } else {
        WRITE_MTIMECMP(0xFFFFFFFFFFFFFFFFULL);
    }

    SysTick_Handler();
    set_csr(mie, MIP_MTIP);
}

void handle_m_soft_interrupt(void)
{
    Software_IRQHandler();
    CV32A65X_clear_soft_irq();
}

/* Invoked for synchronous exceptions in Vectored Mode, and for ALL traps
 * (exceptions + interrupts) when mtvec.MODE == 0 (Direct Mode).
 */
uintptr_t handle_trap(uintptr_t mcause, uintptr_t mepc, uintptr_t mtval)
{
    if ((mcause & MCAUSE_INT) != 0U) {
        uint32_t cause = (uint32_t)(mcause & MCAUSE_CAUSE);
        if (cause == IRQ_M_EXT) {
            External_IRQHandler();
        } else if (cause == IRQ_M_SOFT) {
            handle_m_soft_interrupt();
        } else if (cause == IRQ_M_TIMER) {
            handle_m_timer_interrupt();
        } else {
            Reserved_IRQHandler();
        }
        return mepc;
    }

    return Exception_Handler(mcause, mepc, mtval);
}

#ifdef __cplusplus
}
#endif
