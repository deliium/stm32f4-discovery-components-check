/**
 * @file main.c
 * @brief Демо для STM32F407-Discovery: SysTick, ITM, вывод цифр 0…9 на ЖКИ МЭЛТ МТ-10Т7.
 */

#include <stdint.h>

#include "app_config.h"
#include "itm_trace.h"
#include "melt_mt10t7.h"
#include "timebase.h"

#define MAIN_HEARTBEAT_PERIOD    2048U
#define MAIN_IDLE_DELAY_MS       100U

static void print_boot_banner(void)
{
    itm_trace_puts("STM32F407-Discovery boot, HCLK=");
    itm_trace_print_u32((uint32_t)APP_SYSCLK_HZ);
    itm_trace_puts(" Hz\r\n");

    itm_trace_puts("Display: ");
    itm_trace_puts(melt_mt10t7_banner_line());
    itm_trace_puts("\r\n");
    itm_trace_puts(
        "  Wiring: A0 PE8, WR2 PE9, WR1 PE10, DB0..3 PE11..PE14; "
        "GND; +E 5V; V0=contrast (analog, e.g. R to GND or pot, not MCU)\r\n");
}

int main(void)
{
    uint32_t idle_iterations = 0U;

    itm_trace_init();
    timebase_init((uint32_t)APP_SYSCLK_HZ);

    print_boot_banner();

    if (melt_mt10t7_init()) {
        itm_trace_puts("display: init OK\r\n");
    } else {
        itm_trace_puts("display: init FAILED\r\n");
    }

    melt_mt10t7_show_digits_0_through_9();
    itm_trace_puts("display: digits 0123456789 on positions 0..9\r\n");

    for (;;) {
        idle_iterations++;
        if ((idle_iterations % MAIN_HEARTBEAT_PERIOD) == 0U) {
            itm_trace_puts("main: heartbeat (idle)\r\n");
        }
        timebase_delay_ms(MAIN_IDLE_DELAY_MS);
    }
}
