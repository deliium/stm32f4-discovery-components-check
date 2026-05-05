/**
 * @file main.c
 * @brief Демо для STM32F407-Discovery: SysTick, ITM, вывод на SPI TFT 240x320.
 */

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"
#include "itm_trace.h"
#include "mic_input.h"
#include "oled_ui.h"
#include "sd_spi.h"
#include "tft_spi.h"
#include "timebase.h"

#define MAIN_HEARTBEAT_PERIOD    2048U
#define MAIN_IDLE_DELAY_MS       100U
#define TREE_MAX_DEPTH           4U
#define AUDIO_SAMPLE_RATE_HZ     8000U
#define AUDIO_RECORD_SECONDS     10U
#define AUDIO_SAMPLES_TOTAL      (AUDIO_SAMPLE_RATE_HZ * AUDIO_RECORD_SECONDS)
#define AUDIO_WAV_HEADER_SIZE    44U
#define AUDIO_WAV_TOTAL_BYTES    (AUDIO_WAV_HEADER_SIZE + AUDIO_SAMPLES_TOTAL)

#define RCC_BASE                 0x40023800UL
#define RCC_AHB1ENR              (*(volatile uint32_t *)(RCC_BASE + 0x30UL))
#define RCC_APB2ENR              (*(volatile uint32_t *)(RCC_BASE + 0x44UL))
#define RCC_AHB1ENR_GPIOAEN      (1UL << 0U)
#define GPIOA_BASE               0x40020000UL
#define GPIOA_MODER              (*(volatile uint32_t *)(GPIOA_BASE + 0x00UL))
#define GPIOA_PUPDR              (*(volatile uint32_t *)(GPIOA_BASE + 0x0CUL))
#define GPIOA_IDR                (*(volatile uint32_t *)(GPIOA_BASE + 0x10UL))

#define USER_BUTTON_PIN          0U   /* PA0 */

static uint8_t g_audio_buffer[AUDIO_WAV_TOTAL_BYTES];

/**
 * @brief Формирует имя `RECxxxxx.WAV` для индекса 1..99999.
 */
static void build_record_file_name(uint32_t rec_idx, char file_name[13])
{
    file_name[0] = 'R';
    file_name[1] = 'E';
    file_name[2] = 'C';
    file_name[3] = (char)('0' + ((rec_idx / 10000U) % 10U));
    file_name[4] = (char)('0' + ((rec_idx / 1000U) % 10U));
    file_name[5] = (char)('0' + ((rec_idx / 100U) % 10U));
    file_name[6] = (char)('0' + ((rec_idx / 10U) % 10U));
    file_name[7] = (char)('0' + (rec_idx % 10U));
    file_name[8] = '.';
    file_name[9] = 'W';
    file_name[10] = 'A';
    file_name[11] = 'V';
    file_name[12] = '\0';
}

static void put_u16_le(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8U) & 0xFFU);
}

static void put_u32_le(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v & 0xFFU);
    p[1] = (uint8_t)((v >> 8U) & 0xFFU);
    p[2] = (uint8_t)((v >> 16U) & 0xFFU);
    p[3] = (uint8_t)((v >> 24U) & 0xFFU);
}

static void wav_prepare_header(void)
{
    uint8_t *h = g_audio_buffer;
    uint32_t data_size = AUDIO_SAMPLES_TOTAL;
    uint32_t riff_size = 36U + data_size;

    h[0] = 'R'; h[1] = 'I'; h[2] = 'F'; h[3] = 'F';
    put_u32_le(&h[4], riff_size);
    h[8] = 'W'; h[9] = 'A'; h[10] = 'V'; h[11] = 'E';
    h[12] = 'f'; h[13] = 'm'; h[14] = 't'; h[15] = ' ';
    put_u32_le(&h[16], 16U);
    put_u16_le(&h[20], 1U);    /* PCM */
    put_u16_le(&h[22], 1U);    /* mono */
    put_u32_le(&h[24], AUDIO_SAMPLE_RATE_HZ);
    put_u32_le(&h[28], AUDIO_SAMPLE_RATE_HZ); /* 8-bit mono: byte rate = sample rate */
    put_u16_le(&h[32], 1U);    /* block align */
    put_u16_le(&h[34], 8U);    /* bits per sample */
    h[36] = 'd'; h[37] = 'a'; h[38] = 't'; h[39] = 'a';
    put_u32_le(&h[40], data_size);
}

static void user_button_init(void)
{
    RCC_AHB1ENR |= RCC_AHB1ENR_GPIOAEN;
    GPIOA_MODER &= ~(3UL << (2U * USER_BUTTON_PIN));
    GPIOA_PUPDR &= ~(3UL << (2U * USER_BUTTON_PIN));
}

static bool user_button_is_pressed(void)
{
    return (GPIOA_IDR & (1UL << USER_BUTTON_PIN)) != 0U;
}

static void capture_audio_10s(void)
{
    uint32_t rec_idx;
    char file_name[13];
    bool file_name_found = false;

    oled_ui_show_recording_screen();
    itm_trace_puts("audio: capture start\r\n");

    wav_prepare_header();
    mic_input_capture_u8(&g_audio_buffer[AUDIO_WAV_HEADER_SIZE], AUDIO_SAMPLES_TOTAL, AUDIO_SAMPLE_RATE_HZ);

    itm_trace_puts("audio: capture done, writing SD...\r\n");
    for (rec_idx = 1U; rec_idx <= 99999U; rec_idx++) {
        build_record_file_name(rec_idx, file_name);
        if (!sd_spi_root_file_exists_83(file_name)) {
            file_name_found = true;
            break;
        }
    }

    if (!file_name_found) {
        itm_trace_puts("audio: no free file index\r\n");
        oled_ui_show_record_result(false);
        return;
    }

    oled_ui_show_record_name(file_name);
    itm_trace_puts("audio: saving ");
    itm_trace_puts(file_name);
    itm_trace_puts("\r\n");

    if (sd_spi_write_file_root_83(file_name, g_audio_buffer, AUDIO_WAV_TOTAL_BYTES)) {
        itm_trace_puts("audio: save OK ");
        itm_trace_puts(file_name);
        itm_trace_puts("\r\n");
        oled_ui_show_record_result(true);
    } else {
        itm_trace_puts("audio: save FAILED ");
        itm_trace_puts(file_name);
        itm_trace_puts("\r\n");
        oled_ui_show_record_result(false);
    }
}

static void print_boot_banner(void)
{
    itm_trace_puts("STM32F407-Discovery boot, HCLK=");
    itm_trace_print_u32((uint32_t)APP_SYSCLK_HZ);
    itm_trace_puts(" Hz\r\n");

    itm_trace_puts("Display: ");
    itm_trace_puts(tft_spi_banner_line());
    itm_trace_puts("\r\n");
    itm_trace_puts("  Wiring: SPI1 PA5/PA6/PA7, CS PA4, D/C PB0, RESET PB1, VCC 3V3, GND\r\n");
}

int main(void)
{
    uint32_t idle_iterations = 0U;
    bool prev_button_pressed = false;

    itm_trace_init();
    timebase_init((uint32_t)APP_SYSCLK_HZ);
    user_button_init();
    mic_input_init();

    print_boot_banner();

    if (tft_spi_init()) {
        itm_trace_puts("display: init OK\r\n");
    } else {
        itm_trace_puts("display: init FAILED\r\n");
    }

    if (sd_spi_init()) {
        itm_trace_puts("sd: init OK, type=");
        itm_trace_puts(sd_spi_is_high_capacity() ? "SDHC/SDXC" : "SDSC");
        itm_trace_puts("\r\n");
        sd_spi_print_root_dir_itm();
        oled_ui_draw_sd_tree(37U, TREE_MAX_DEPTH);
        itm_trace_puts("display: sd tree rendered\r\n");
    } else {
        itm_trace_puts("sd: init FAILED\r\n");
        tft_spi_fill_screen(0x0000U);
        tft_spi_draw_text(0U, 0U, "SD INIT FAILED", 0xF800U, 0x0000U);
    }

    for (;;) {
        bool pressed = user_button_is_pressed();
        if (pressed && !prev_button_pressed) {
            capture_audio_10s();
            oled_ui_draw_sd_tree(37U, TREE_MAX_DEPTH);
        }
        prev_button_pressed = pressed;

        idle_iterations++;
        if ((idle_iterations % MAIN_HEARTBEAT_PERIOD) == 0U) {
            itm_trace_puts("main: heartbeat (idle)\r\n");
        }
        timebase_delay_ms(MAIN_IDLE_DELAY_MS);
    }
}
