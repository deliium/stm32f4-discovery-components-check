/**
 * @file timebase.h
 * @brief SysTick: счётчик миллисекунд и задержки (блокирующие).
 */

#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

/**
 * Инициализирует SysTick на 1 тик = 1 мс (источник — ядро HCLK).
 * @param hclk_hz частота HCLK в герцах (см. app_config.h).
 */
void timebase_init(uint32_t hclk_hz);

/**
 * Блокирующая задержка (busy-wait по счётчику SysTick).
 * @param ms число миллисекунд
 */
void timebase_delay_ms(uint32_t ms);

#endif /* TIMEBASE_H */
