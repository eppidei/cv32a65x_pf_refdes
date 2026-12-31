/* Bare-Metal CPU Self-Test, Fabric Peripheral Verification, and Cross-Core
 * Benchmark Entry Point for OpenHW CVA6 (cv32a65x) on PolarFire and PolarFire
 * SoC FPGAs.
 *
 * Inspect results via JTAG debugger Expressions or LSRAM mailboxes:
 *   - g_selftest_report.magic_status    == 0xC0FFEE00 (PASS, 15/15, 0x8000FF00)
 *   - g_fabric_test_report.magic_status == 0xFAB10000 (PASS, Suite A & B)
 *   - g_benchmark_report.magic_status   == 0xBE4C0000 (PASS, 6 kernels, 0x8000FE00)
 */
#include <stdint.h>
#include "cv32a65x_hal/cv32a65x_hal.h"
#include "cv32a65x_selftest.h"
#include "cv32a65x_fabric_periph_test.h"
#include "cv32a65x_benchmark.h"

#ifdef MSCC_STDIO_THRU_CORE_UART_APB
#include <stdio.h>
#endif

volatile uint32_t g_heartbeat_counter       = 0U;
volatile uint32_t g_rerun_apb_suite_req     = 0U;
volatile uint32_t g_rerun_fab_irq_suite_req = 0U;
volatile uint32_t g_rerun_benchmark_req     = 0U;

int main(void)
{
    /* Snapshot hardware-configured CLINT reset prescaler (72 MHz vs 45 MHz)
     * before self-test or benchmark temporarily modifies MTIME_PRESCALER.
     */
    g_boot_mtime_prescaler = CV32A65X_get_mtime_prescaler();
    if (g_boot_mtime_prescaler < 10U) {
        g_boot_mtime_prescaler = 72U;
    }

    uint32_t st_err  = CV32A65X_run_full_selftest();
    uint32_t fab_err = CV32A65X_run_fabric_periph_tests();
    uint32_t bm_err  = CV32A65X_run_benchmark();

#ifdef MSCC_STDIO_THRU_CORE_UART_APB
    printf("\r\n=== CV32A65X 15-Suite Architectural CPU Self-Test ===\r\n");
    printf("Status      : %s (0x%08lx), Mask: 0x%04lx / 0x7FFF\r\n",
           (st_err == 0U) ? "PASS" : "FAIL",
           (unsigned long)g_selftest_report.magic_status,
           (unsigned long)g_selftest_report.passed_mask);
    printf("Fabric Test : %s (0x%08lx)\r\n",
           (fab_err == 0U) ? "PASS" : "FAIL",
           (unsigned long)g_fabric_test_report.magic_status);
    printf("Benchmark   : %s (0x%08lx), Score=%lu (Arch/MHz=%lu, IPC=%lu.%03lu @ %lu MHz)\r\n",
           (bm_err == 0U) ? "PASS" : "FAIL",
           (unsigned long)g_benchmark_report.magic_status,
           (unsigned long)g_benchmark_report.family_perf_score,
           (unsigned long)g_benchmark_report.arch_score_per_mhz,
           (unsigned long)(g_benchmark_report.overall_ipc_x1000 / 1000UL),
           (unsigned long)(g_benchmark_report.overall_ipc_x1000 % 1000UL),
           (unsigned long)g_benchmark_report.effective_clk_mhz);
#else
    (void)st_err;
    (void)fab_err;
    (void)bm_err;
#endif

    while (1) {
        if (g_rerun_apb_suite_req != 0U) {
            g_rerun_apb_suite_req = 0U;
            (void)CV32A65X_run_apb_bridge_suite();
        }
        if (g_rerun_fab_irq_suite_req != 0U) {
            g_rerun_fab_irq_suite_req = 0U;
            (void)CV32A65X_run_fabric_17irq_lsram_suite();
        }
        if (g_rerun_benchmark_req != 0U) {
            g_rerun_benchmark_req = 0U;
            (void)CV32A65X_run_benchmark();
        }
        g_heartbeat_counter++;
        CV32A65X_delay_cycles(50000ULL);
    }
}
