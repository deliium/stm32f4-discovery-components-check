/**
 * @file itm_trace.h
 * @brief Простое логирование через CoreSight ITM Stimulus Port 0 (просматривается по SWO/ST-Link SWV).
 */

#ifndef ITM_TRACE_H
#define ITM_TRACE_H

#include <stdint.h>

/**
 * DEMCR/TRCENA на Cortex-M + разблокировка ITM, активация стимуляционного канала TER port 0.
 *
 * Отдельно на стороне ПК нужно включить трассировку async SWO (частота SWCLK не настраивается
 * здесь — это параметр GDB/OpenOCD/IDE).
 */
void itm_trace_init(void);

/** Один символ через FIFO стимуля; при переполнении/отключении трассы возможен drop по timeout. */
void itm_trace_putchar(char c);

/** Строковая обёртка без форматирования. */
void itm_trace_puts(const char *s);

/** Компактная печать `uint32_t` decimal без нулевого старшего паддинга. */
void itm_trace_print_u32(uint32_t val);

/** Однобайтовое hex-представление с префиксом «0x». */
void itm_trace_print_hex_u8(uint8_t v);

#endif /* ITM_TRACE_H */
