/**
 * @file main.c
 * @brief Приложение: инициализация платформы (ITM, SysTick, SPI OLED), демонстрационный текст.
 *
 * Последовательность этапов намеренно линейная: отладчик видит понятную хронологию в ITM порту 0.
 */

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "itm_trace.h"
#include "oled_text.h"
#include "ssd1306_spi.h"
#include "timebase.h"

/** Поля символов от левого края пикселей (немного воздуха от рамки модуля). */
#define DEMO_TEXT_MARGIN_X       4U
/** Страницы 1/3/5 — три разнесённые текстовые линии (страница = полоса 8 px высотой). */
#define DEMO_PAGE_LINE_TOP       1U
#define DEMO_PAGE_LINE_MID       3U
#define DEMO_PAGE_LINE_BOTTOM    5U
/** Количество итераций основного цикла между сообщениями о «heartbeat» (~204.8 сек при шаге 100 ms). */
#define MAIN_HEARTBEAT_PERIOD    2048U
/** Основной цикл: только «дышим» чтобы не блокировать отладчик; отрисовка статична. */
#define MAIN_IDLE_DELAY_MS       100U

/**
 * Связка технических параметров сборки OLED в человекочитаемый текст SWO без printf.
 *
 * Компилятор НЕ включает stdio; экономия памяти — разбор строк вручную через itm_trace_*.
 */
static void print_boot_and_oled_banner(void)
{
    itm_trace_puts("STM32F407-Discovery boot, HCLK=");
    itm_trace_print_u32((uint32_t)APP_SYSCLK_HZ);
    itm_trace_puts(" Hz\r\n");

    itm_trace_puts("SPI OLED preset: ");
    itm_trace_puts(ssd1306_spi_panel_label());
    itm_trace_puts(" (chip ");
    itm_trace_puts(ssd1306_spi_driver_name());
    itm_trace_puts(")\r\n");

    itm_trace_puts("  Wiring: SCK PA5 MOSI PA7 CS PA4 DC PB0 RES PC0\r\n");
    itm_trace_puts("  Raster: ");
    itm_trace_print_u32(SSD1306_SPI_WIDTH);
    itm_trace_puts("x");
    itm_trace_print_u32(SSD1306_SPI_HEIGHT);
    itm_trace_puts(" px framebuffer ");
    itm_trace_print_u32(SSD1306_SPI_BUFLEN);
    itm_trace_puts(" bytes\r\n");
}

/**
 * Однократная отрисовка демонстрационного набора строк в буфер и высылка контроллеру OLED.
 *
 * После любых мутаций `ssd1306_spi_fb_ptr()` вызывать `ssd1306_spi_flush()` — иначе матрица
 * остаётся в состоянии прошлой передачи.
 */
static void draw_demo_text_ui(void)
{
    ssd1306_spi_fb_clear(0x00U);

    (void)oled_text_draw_str(DEMO_TEXT_MARGIN_X, DEMO_PAGE_LINE_TOP, "STM32F407 OLED", false);
    (void)oled_text_draw_str(DEMO_TEXT_MARGIN_X, DEMO_PAGE_LINE_MID, ssd1306_spi_panel_label(), false);
    (void)oled_text_draw_str(DEMO_TEXT_MARGIN_X, DEMO_PAGE_LINE_BOTTOM, "SPI text demo", false);

    ssd1306_spi_flush();
}

int main(void)
{
    uint32_t idle_iterations = 0U;

    itm_trace_init();

    /*
     * Важно порядково: OLED ожидания делаются через SysTick миллисекундами (RES timeout),
     * инициализируем таймер до обращений к железному драйверу.
     */
    timebase_init((uint32_t)APP_SYSCLK_HZ);

    print_boot_and_oled_banner();

    /* Внутри: поднятие GPIO/SPI и длинная гребёнка конфигурирующих команд контроллера. */
    if (ssd1306_spi_display_init()) {
        itm_trace_puts("OLED: controller init OK (includes first flush in driver)\r\n");
    } else {
        /* Сейчас ветки init всегда true; поле расширяемо кодами ошибок железной шины будущего. */
        itm_trace_puts("OLED: controller init FAILED\r\n");
    }

    draw_demo_text_ui();
    itm_trace_puts("OLED: framebuffer demo text flushed to panel\r\n");

    for (;;) {
        idle_iterations++;
        if ((idle_iterations % MAIN_HEARTBEAT_PERIOD) == 0U) {
            itm_trace_puts("main: heartbeat (idle, static frame)\r\n");
        }
        timebase_delay_ms(MAIN_IDLE_DELAY_MS);
    }
}
