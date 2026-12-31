/* Default FPGA hardware design configuration for OpenHW CVA6 (cv32a65x) across
 * PolarFire and PolarFire SoC targets (MPF300 Splash Kit, MPF300 Video Kit,
 * and MPFS250 Video Kit).
 */
#ifndef FPGA_DESIGN_CONFIG_H_
#define FPGA_DESIGN_CONFIG_H_

/* System / CPU fabric clock frequency in Hz (PF_CCC_* OUT0_FABCLK_0):
 *   - 72000000UL (72 MHz): Core-Only Optimized flavours (CPU_SYS*_OPTIMIZED)
 *   - 45000000UL (45 MHz): Full CV-X-IF Coprocessor flavours (CPU_SYS*_ORIG)
 */
#ifndef SYS_CLK_FREQ
#define SYS_CLK_FREQ                    72000000UL
#endif

/* Internal OBI CLINT base address (INTERNAL_CLINT = 1) */
#ifndef CV32A65X_CLINT_BASE_ADDR
#define CV32A65X_CLINT_BASE_ADDR        0x02000000UL
#endif

/* Main AXI4 LSRAM region (PF_SRAM_AHBL_AXI_C0: 64 KB @ 0x8000_0000) */
#define PF_LSRAM_BASE_ADDR              0x80000000UL
#define PF_LSRAM_SIZE_BYTES             (64UL * 1024UL)

/* Optional APB3 peripheral base addresses (CoreAPB3 @ 0x7000_0000..0x7FFF_FFFF) */
#define MIV_ESS_PLIC_BASE_ADDR          0x70000000UL
#define COREUARTAPB0_BASE_ADDR          0x71000000UL
#define MIV_MTIMER_BASE_ADDR            0x72000000UL
#define COREGPIO_IN_BASE_ADDR           0x73000000UL
#define CORETIMER0_BASE_ADDR            0x74000000UL
#define COREGPIO_OUT_BASE_ADDR          0x75000000UL
#define CORESPI_BASE_ADDR               0x76000000UL

/* Pure-Fabric 17-Channel IRQ + Periodic Timer + Dual-Port LSRAM APB3 Peripheral (Slot 7) */
#define CV32A65X_FAB_PERIPH_BASE_ADDR   0x77000000UL

/* Define MSCC_STDIO_THRU_CORE_UART_APB once CoreUARTapb is connected in SmartDesign */
/* #define MSCC_STDIO_THRU_CORE_UART_APB */
#ifndef MSCC_STDIO_UART_BASE_ADDR
#define MSCC_STDIO_UART_BASE_ADDR       COREUARTAPB0_BASE_ADDR
#endif
#ifndef MSCC_STDIO_BAUD_VALUE
#define MSCC_STDIO_BAUD_VALUE           115200UL
#endif

#endif /* FPGA_DESIGN_CONFIG_H_ */
