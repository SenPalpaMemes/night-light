/* SPDX-License-Identifier: GPL-3.0-only */
#include "hw.h"
#include "osos-2.0.5.h"
#include <stddef.h>

typedef int (*pmu_read_fn)(uint32_t reg, uint32_t count, void *buf);
typedef int (*pmu_write_fn)(uint32_t reg, uint32_t count, const void *buf);
typedef void (*lock_fn)(void);

#define PMU_READ ((pmu_read_fn)ADDR_PMU_ReadRegisters)
#define PMU_WRITE ((pmu_write_fn)ADDR_PMU_WriteRegisters)
#define LOCK_A ((lock_fn)ADDR_PMU_Lock)
#define LOCK_B ((lock_fn)ADDR_I2C0_Lock)
#define UNLOCK_B ((lock_fn)ADDR_I2C0_Unlock)
#define UNLOCK_A ((lock_fn)ADDR_PMU_Unlock)
#define LEVEL_MAX_BYTE ((volatile uint8_t *)ADDR_PMU_BacklightMaxLevel)
#define LEVEL_CACHE ((volatile uint8_t *)ADDR_PMU_BacklightLevel)

static const struct {
  uint32_t address, word;
} expected[] = {
    {ADDR_PMU_ReadRegisters, 0xe92d40f8},               /* push {r3-r7, lr} */
    {SITE_PMU_ReadRegisters_Address_word, 0xe3a00073},  /* mov r0, #0x73 */
    {ADDR_PMU_WriteRegisters, 0xe92d401c},              /* push {r2-r4, lr} */
    {SITE_PMU_WriteRegisters_Address_word, 0xe3a00073}, /* mov r0, #0x73 */
    {SITE_PMU_SetBacklightLevel_MinLevel_word, 0xe3500006}, /* cmp r0, #6 */
    {SITE_PMU_BacklightMaxLevel_literal, ADDR_PMU_BacklightMaxLevel},
    {SITE_PMU_BacklightLevel_literal, ADDR_PMU_BacklightLevel},
    {ADDR_PMU_Lock, 0xe3a00011},    /* mov r0, #17 */
    {ADDR_I2C0_Lock, 0xe3a00005},   /* mov r0, #5 */
    {ADDR_I2C0_Unlock, 0xe3a00005}, /* mov r0, #5 */
    {ADDR_PMU_Unlock, 0xe3a00011},  /* mov r0, #17 */
};

static int ok = -1;

int hw_check(void) {
  if (ok < 0) {
    ok = 1;
    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++)
      if (*(const volatile uint32_t *)expected[i].address != expected[i].word)
        ok = 0;
  }
  return ok;
}

int hw_read(uint8_t reg, uint8_t *out) {
  if (!hw_check())
    return -1;
  LOCK_A();
  LOCK_B();
  int status = PMU_READ(reg, 1, out);
  UNLOCK_B();
  UNLOCK_A();
  return status;
}

int hw_write(uint8_t reg, uint8_t value) {
  if (!hw_check())
    return -1;
  uint8_t byte = value;
  LOCK_A();
  LOCK_B();
  int status = PMU_WRITE(reg, 1, &byte);
  UNLOCK_B();
  UNLOCK_A();
  return status;
}

int hw_cached_level(void) { return hw_check() ? *LEVEL_CACHE : -1; }

void hw_set_cached_level(uint8_t level) {
  if (hw_check())
    *LEVEL_CACHE = level;
}

int hw_stock_max(void) { return hw_check() ? *LEVEL_MAX_BYTE : -1; }
