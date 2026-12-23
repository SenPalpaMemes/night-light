/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef BACKLIGHT_PROBE_HW_H
#define BACKLIGHT_PROBE_HW_H
#include <stdint.h>

/* Apple OSOS 2.0.5 PMU access, by the names in osos-2.0.5.h:
 *   PMU_ReadRegisters(reg, count, buf)    I2C 0x73 (0xE6 >> 1)
 *   PMU_WriteRegisters(reg, count, buf)   returns 0 on success
 *   PMU_SetBacklightLevel(level): clamps to [6, PMU_BacklightMaxLevel], caches
 *               the level in PMU_BacklightLevel and writes PMU register 0x28.
 * Apple brackets PMU access with PMU_Lock and I2C0_Lock and their releases
 * I2C0_Unlock and PMU_Unlock; so does this module.
 * The stock floor is the `cmp r0, #6 / movcc r0, #6` at
 * SITE_PMU_SetBacklightLevel_MinLevel_word. */

enum { STOCK_FLOOR = 6 };

/* 1 when every Apple function above holds the instruction words this module
 * was written against; nothing touches the PMU otherwise. */
int hw_check(void);
int hw_read(uint8_t reg, uint8_t *out);
int hw_write(uint8_t reg, uint8_t value);
/* Apple's level cache and ceiling. */
int hw_cached_level(void);
void hw_set_cached_level(uint8_t level);
int hw_stock_max(void);

#endif
