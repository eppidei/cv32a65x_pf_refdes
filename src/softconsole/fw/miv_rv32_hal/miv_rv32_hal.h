/* Compatibility forwarding header for ext_repos/platform.
 *
 * Placing -I <repo_root>/src/softconsole/fw before -I <repo_root>/ext_repos/platform
 * allows ext_repos/platform/hal/hal_irq.c and FPGA soft-IP drivers to compile
 * directly against cv32a65x_hal without modifying ext_repos/platform.
 */
#ifndef MIV_RV32_HAL_COMPAT_SHIM_H
#define MIV_RV32_HAL_COMPAT_SHIM_H

#include "cv32a65x_hal/cv32a65x_hal.h"

#endif /* MIV_RV32_HAL_COMPAT_SHIM_H */
