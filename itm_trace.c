/**
 * @file itm_trace.c
 * @brief Реализация вывода через ITM Stimulus register 0.
 */

#include "itm_trace.h"

#include <stdint.h>

#define ITM_STIM0           (*(volatile uint32_t *)0xE0000000UL)
#define ITM_TER             (*(volatile uint32_t *)0xE0000E00UL)
#define ITM_TCR             (*(volatile uint32_t *)0xE0000E80UL)
#define ITM_LAR             (*(volatile uint32_t *)0xE0000FB0UL)
#define DEMCR               (*(volatile uint32_t *)0xE000EDFCUL)
#define DEMCR_TRCENA        (1UL << 24)

#define DBGMCU_BASE         0xE0042000UL
#define DBGMCU_CR           (*(volatile uint32_t *)(DBGMCU_BASE + 0x04UL))
#define DBGMCU_CR_TRACE_IOEN       (1UL << 5)
#define DBGMCU_CR_TRACE_MODE_ASYNC (0UL << 6)

void itm_trace_init(void)
{
    DEMCR |= DEMCR_TRCENA;
    DBGMCU_CR |= DBGMCU_CR_TRACE_IOEN | DBGMCU_CR_TRACE_MODE_ASYNC;

    ITM_LAR = 0xC5ACCE55UL;
    ITM_TCR = 1UL;
    ITM_TER = 1UL;
}

void itm_trace_putchar(char c)
{
    uint32_t timeout = 10000U;

    if (((ITM_TCR & 1UL) == 0U) || ((ITM_TER & 1UL) == 0U)) {
        return;
    }

    while (((ITM_STIM0 & 1UL) == 0U) && (timeout > 0U)) {
        timeout--;
    }
    if (timeout == 0U) {
        return;
    }

    ITM_STIM0 = (uint8_t)c;
}

void itm_trace_puts(const char *s)
{
    while (*s != '\0') {
        itm_trace_putchar(*s++);
    }
}

void itm_trace_print_u32(uint32_t val)
{
    char buf[11];
    int idx = 10;

    buf[idx] = '\0';

    if (val == 0U) {
        itm_trace_putchar('0');
        return;
    }

    while ((val != 0U) && (idx > 0)) {
        idx--;
        buf[idx] = (char)('0' + (val % 10U));
        val /= 10U;
    }
    itm_trace_puts(&buf[idx]);
}

void itm_trace_print_hex_u8(uint8_t v)
{
    static const char hex[] = "0123456789ABCDEF";

    itm_trace_puts("0x");
    itm_trace_putchar(hex[(v >> 4) & 0x0FU]);
    itm_trace_putchar(hex[v & 0x0FU]);
}
