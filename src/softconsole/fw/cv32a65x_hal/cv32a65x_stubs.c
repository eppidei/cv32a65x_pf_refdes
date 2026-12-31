/* Weak default trap and interrupt handlers for OpenHW CVA6 (cv32a65x). */
#include <stdint.h>
#include <unistd.h>
#include "cv32a65x_hal.h"

#ifdef __cplusplus
extern "C" {
#endif

__attribute__((weak)) uintptr_t Exception_Handler(uintptr_t mcause, uintptr_t mepc, uintptr_t mtval)
{
    (void)mcause;
    (void)mepc;
    (void)mtval;
    __asm__ volatile ("ebreak");
    while (1) {}
    return mepc;
}

__attribute__((weak)) void Software_IRQHandler(void)
{
}

__attribute__((weak)) void SysTick_Handler(void)
{
}

__attribute__((weak)) void External_IRQHandler(void)
{
}

__attribute__((weak)) void Reserved_IRQHandler(void)
{
}

#ifdef __cplusplus
}
#endif
