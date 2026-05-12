/**
 * @file timebase.h
 * @brief Миллисекундная таймерная база на SysTick (фиксированный HCLK-счётчик 1 ms).
 */

#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

/**
 * Включает SysTick Reload на (hclk_hz / 1000) − 1 тик при SOURCE = processor clock,
 * TICKINT включается — обработчик в timebase.c увеличивает счётчик.
 *
 * @param hclk_hz частота HCLK после сброса/перенастройки RCC; должно совпадать с APP_SYSCLK_HZ
 * пока приложение явно не переключает PLL.
 *
 * Замечание: вызовы из разных задач ISR-free OK; ISR SysTick конфликтов с NVIC приоритетами здесь не настраивается.
 */
void timebase_init(uint32_t hclk_hz);

/** Монотонное время от boot в миллисекундах (из SysTick ISR). Подходит для игровых таймеров. */
uint32_t timebase_now_ms(void);

/**
 * Блокирующее ожидание относительно монотонно растущего счётчика прерывания SysTick.
 *
 * Вычитание выполняется в беззнаковой арифметике: корректно переживает переполнение `uint32_t`
 * каждые ~49 суток при 1 ms тика (стандартный приём CMSIS).
 *
 * Interrupts должны быть глобально разрешены, иначе счётчик никогда не изменится → вечный цикл.
 */
void timebase_delay_ms(uint32_t ms);

#endif /* TIMEBASE_H */
