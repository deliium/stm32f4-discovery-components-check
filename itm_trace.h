/**
 * @file itm_trace.h
 * @brief Вывод отладочных строк в ITM (Stimulus port 0), SWO на ST-Link.
 */

#ifndef ITM_TRACE_H
#define ITM_TRACE_H

#include <stdint.h>

/** Включает трассировку CoreSight/ITM для STM32F4 (async SWO). */
void itm_trace_init(void);

/** Один символ в ITM port 0 (без буферизации). */
void itm_trace_putchar(char c);

/** ASCII-строка до завершающего '\\0'. */
void itm_trace_puts(const char *s);

/** Беззнаковое десятичное число. */
void itm_trace_print_u32(uint32_t val);

/** Байт в виде 0xAB. */
void itm_trace_print_hex_u8(uint8_t v);

#endif /* ITM_TRACE_H */
