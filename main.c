/**
 * @file main.c
 * @brief Демо для STM32F407-Discovery: SysTick, вывод в ITM, текст на Nokia 5110.
 *
 * Порядок старта важен для задержек дисплея: сначала инициализация трассировки и timebase,
 * затем драйвер PCD8544 (внутри используются миллисекундные паузы после RST).
 */

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "itm_trace.h"
#include "nokia5110_spi.h"
#include "oled_text.h"
#include "timebase.h"

/* Три строки в полосах по 8 px (страницы буфера): верх / середина / низ. */
#define DEMO_TEXT_MARGIN_X       2U
#define DEMO_PAGE_LINE_TOP       0U
#define DEMO_PAGE_LINE_MID       2U
#define DEMO_PAGE_LINE_BOTTOM    4U

#define MAIN_HEARTBEAT_PERIOD    2048U
#define MAIN_IDLE_DELAY_MS       100U

static void print_boot_banner(void)
{
    itm_trace_puts("STM32F407-Discovery boot, HCLK=");
    itm_trace_print_u32((uint32_t)APP_SYSCLK_HZ);
    itm_trace_puts(" Hz\r\n");

    itm_trace_puts("Display: ");
    itm_trace_puts(nokia5110_spi_banner_line());
    itm_trace_puts("\r\n");

    itm_trace_puts(
        "  Wiring: CLK PA5, DIN PA7, CE PA4, DC PB0, RST PC0; "
        "GND common; Vcc 3.3V or 5V per module\r\n");
    itm_trace_puts("  Raster: ");
    itm_trace_print_u32(NOKIA5110_SPI_WIDTH);
    itm_trace_puts("x");
    itm_trace_print_u32(NOKIA5110_SPI_HEIGHT);
    itm_trace_puts(" px framebuffer ");
    itm_trace_print_u32(NOKIA5110_SPI_BUFLEN);
    itm_trace_puts(" bytes\r\n");
}

static void draw_demo_text_ui(void)
{
    /* 0x00 — «светлый» фон на ЖК Nokia (пиксель RAM = 0). */
    nokia5110_spi_fb_clear(0x00U);

    (void)oled_text_draw_str(DEMO_TEXT_MARGIN_X, DEMO_PAGE_LINE_TOP, "STM32F407", false);
    (void)oled_text_draw_str(DEMO_TEXT_MARGIN_X, DEMO_PAGE_LINE_MID, "Nokia 5110", false);
    (void)oled_text_draw_str(DEMO_TEXT_MARGIN_X, DEMO_PAGE_LINE_BOTTOM, "SPI text demo", false);

    nokia5110_spi_flush();
}

int main(void)
{
    uint32_t idle_iterations = 0U;

    itm_trace_init();
    timebase_init((uint32_t)APP_SYSCLK_HZ);

    print_boot_banner();

    if (nokia5110_spi_display_init()) {
        itm_trace_puts("display: init OK\r\n");
    } else {
        itm_trace_puts("display: init FAILED\r\n");
    }

    draw_demo_text_ui();
    itm_trace_puts("display: demo text flushed\r\n");

    for (;;) {
        idle_iterations++;
        if ((idle_iterations % MAIN_HEARTBEAT_PERIOD) == 0U) {
            itm_trace_puts("main: heartbeat (idle)\r\n");
        }
        timebase_delay_ms(MAIN_IDLE_DELAY_MS);
    }
}
