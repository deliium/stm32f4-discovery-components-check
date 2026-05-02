/**
 * @file timebase.c
 * @brief Реализация тайм-базы на SysTick.
 */

#include "timebase.h"

#include <stdint.h>

/* CMSIS-style регистры SysTick */
#define SYST_CSR            (*(volatile uint32_t *)0xE000E010UL)
#define SYST_RVR            (*(volatile uint32_t *)0xE000E014UL)
#define SYST_CVR            (*(volatile uint32_t *)0xE000E018UL)
#define SYST_CSR_ENABLE     (1UL << 0)
#define SYST_CSR_TICKINT    (1UL << 1)
#define SYST_CSR_CLKSOURCE  (1UL << 2)

static volatile uint32_t s_ticks_ms;

void SysTick_Handler(void)
{
    s_ticks_ms++;
}

void timebase_init(uint32_t hclk_hz)
{
    SYST_RVR = (hclk_hz / 1000U) - 1U;
    SYST_CVR = 0U;
    SYST_CSR = SYST_CSR_ENABLE | SYST_CSR_TICKINT | SYST_CSR_CLKSOURCE;
}

void timebase_delay_ms(uint32_t ms)
{
    uint32_t start = s_ticks_ms;

    while ((s_ticks_ms - start) < ms) {
    }
}
