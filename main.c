/*
 * STM32F4-Discovery (STM32F407VG) - minimal ITM/SWO text output
 *
 * This firmware only initializes SysTick and ITM stimulus port 0, then prints
 * a heartbeat line once per second.
 */

#include <stdint.h>

/* SysTick */
#define SYST_CSR            (*(volatile uint32_t *)0xE000E010)
#define SYST_RVR            (*(volatile uint32_t *)0xE000E014)
#define SYST_CVR            (*(volatile uint32_t *)0xE000E018)
#define SYST_CSR_ENABLE     (1UL << 0)
#define SYST_CSR_TICKINT    (1UL << 1)
#define SYST_CSR_CLKSOURCE  (1UL << 2)

/* ITM / CoreSight */
#define ITM_STIM0           (*(volatile uint32_t *)0xE0000000)
#define ITM_TER             (*(volatile uint32_t *)0xE0000E00)
#define ITM_TCR             (*(volatile uint32_t *)0xE0000E80)
#define ITM_LAR             (*(volatile uint32_t *)0xE0000FB0)
#define DEMCR               (*(volatile uint32_t *)0xE000EDFC)
#define DEMCR_TRCENA        (1UL << 24)

/* DBGMCU (STM32F4) */
#define DBGMCU_BASE                 0xE0042000UL
#define DBGMCU_CR                   (*(volatile uint32_t *)(DBGMCU_BASE + 0x04))
#define DBGMCU_CR_TRACE_IOEN        (1UL << 5)
#define DBGMCU_CR_TRACE_MODE_ASYNC  (0UL << 6)

static volatile uint32_t s_ticks;
static const uint32_t s_hclk_hz = 16000000UL; /* Default HSI on STM32F407. */

void SysTick_Handler(void)
{
    s_ticks++;
}

static void delay_ms(uint32_t ms)
{
    uint32_t start = s_ticks;
    while ((s_ticks - start) < ms) {
    }
}

static void itm_init(void)
{
    DEMCR |= DEMCR_TRCENA;
    DBGMCU_CR |= DBGMCU_CR_TRACE_IOEN | DBGMCU_CR_TRACE_MODE_ASYNC;

    ITM_LAR = 0xC5ACCE55UL;
    ITM_TCR = 1UL; /* ITMENA */
    ITM_TER = 1UL; /* Stimulus port 0 */
}

static void itm_putchar(char c)
{
    if ((ITM_TCR & 1UL) == 0U || (ITM_TER & 1UL) == 0U) {
        return;
    }

    /* Avoid blocking forever when no SWO consumer is attached. */
    uint32_t timeout = 10000U;
    while (((ITM_STIM0 & 1UL) == 0U) && (timeout > 0U)) {
        timeout--;
    }
    if (timeout == 0U) {
        return;
    }

    ITM_STIM0 = (uint8_t)c;
}

static void itm_puts(const char *s)
{
    while (*s != '\0') {
        itm_putchar(*s++);
    }
}

static void itm_print_u32(uint32_t val)
{
    char buf[11];
    int idx = 10;
    buf[idx] = '\0';

    if (val == 0U) {
        itm_putchar('0');
        return;
    }

    while ((val != 0U) && (idx > 0)) {
        idx--;
        buf[idx] = (char)('0' + (val % 10U));
        val /= 10U;
    }

    itm_puts(&buf[idx]);
}

int main(void)
{
    itm_init();

    SYST_RVR = (s_hclk_hz / 1000U) - 1U; /* 1 ms tick */
    SYST_CVR = 0U;
    SYST_CSR = SYST_CSR_ENABLE | SYST_CSR_TICKINT | SYST_CSR_CLKSOURCE;

    itm_puts("STM32F4-DISCO (F407) ITM online\r\n");
    itm_puts("HCLK=");
    itm_print_u32(s_hclk_hz);
    itm_puts("\r\n");

    uint32_t hb = 0U;
    while (1) {
        delay_ms(1000U);
        itm_puts("HB ");
        itm_print_u32(hb++);
        itm_puts("\r\n");
    }
}
