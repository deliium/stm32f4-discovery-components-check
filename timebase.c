/**
 * @file timebase.c
 * @brief Обработчик SysTick и задержки.
 *
 * `SysTick_Handler` должен переопределить слабый символ из вектора startup (если в startup
 * прописано __weak alias Default_Handler на SysTick_Handler, сильное определение здесь побеждает
 * при линковке). Убедитесь, что в таблице векторов адрес ISR указывает на наш обработчик.
 */

#include "timebase.h"

#include <stdint.h>

#define SYST_CSR            (*(volatile uint32_t *)0xE000E010UL)
#define SYST_RVR            (*(volatile uint32_t *)0xE000E014UL)
#define SYST_CVR            (*(volatile uint32_t *)0xE000E018UL)
#define SYST_CSR_ENABLE     (1UL << 0)
#define SYST_CSR_TICKINT    (1UL << 1)
#define SYST_CSR_CLKSOURCE  (1UL << 2)

/** Инкремент только из SysTick ISR — переменную читает `timebase_delay_ms` основной контекстами. */
static volatile uint32_t s_ticks_ms;

void SysTick_Handler(void)
{
    s_ticks_ms++;
}

void timebase_init(uint32_t hclk_hz)
{
    uint32_t reload = (hclk_hz / 1000U) - 1U;

    SYST_RVR = reload;
    SYST_CVR = 0U;
    SYST_CSR = SYST_CSR_ENABLE | SYST_CSR_TICKINT | SYST_CSR_CLKSOURCE;
}

uint32_t timebase_now_ms(void)
{
    return s_ticks_ms;
}

void timebase_delay_ms(uint32_t ms)
{
    uint32_t start = s_ticks_ms;

    while ((uint32_t)(s_ticks_ms - start) < ms) {
        /* Осознанное «busy wait» только по времени между прерываниями SysTick. */
    }
}
