#include "max7219.h"

#include "app_config.h"
#include "spi_common.h"

#include <stddef.h>

#define REG_NOOP         0x00U
#define REG_DIGIT0       0x01U
#define REG_DECODE       0x09U
#define REG_INTENSITY    0x0AU
#define REG_SCANLIMIT    0x0BU
#define REG_SHUTDOWN     0x0CU
#define REG_DISPTEST     0x0FU

#define MATRIX_COLS  8U
#define TOTAL_COLS   (MATRIX_COLS * (uint32_t)APP_MAX7219_NUM_DEVICES)

static uint8_t g_demo_col;

static uint16_t pack_cmd(uint8_t reg, uint8_t data)
{
    return (uint16_t)(((uint16_t)reg << 8) | (uint16_t)data);
}

/**
 * Отправить пакеты: packets[0] — дальнее от MCU каскадное устройство, последний — ближайшее.
 */
static void spi_write_chain(const uint16_t *packets_far_to_near, uint32_t num_devices)
{
    uint32_t i;

    spi_common_set_max7219_cs(false);
    for (i = 0U; i < num_devices; i++) {
        uint16_t w = packets_far_to_near[i];
        (void)spi_common_xfer_u8((uint8_t)(w >> 8U), APP_SPI_TIMEOUT_LOOPS, 0);
        (void)spi_common_xfer_u8((uint8_t)(w & 0xFFU), APP_SPI_TIMEOUT_LOOPS, 0);
    }
    spi_common_set_max7219_cs(true);
}

static void write_all_devices(uint8_t reg, uint8_t data)
{
    uint16_t buf[8];
    uint32_t n = (uint32_t)APP_MAX7219_NUM_DEVICES;
    uint32_t i;
    uint16_t w = pack_cmd(reg, data);

    if (n > 8U) {
        n = 8U;
    }
    for (i = 0U; i < n; i++) {
        buf[i] = w;
    }
    spi_write_chain(buf, n);
}

static void write_digit_row(uint8_t row_index1_8, uint8_t line_value)
{
    uint16_t buf[8];
    uint32_t n = (uint32_t)APP_MAX7219_NUM_DEVICES;
    uint32_t i;

    if (n > 8U) {
        n = 8U;
    }
    for (i = 0U; i < n; i++) {
        buf[i] = pack_cmd((uint8_t)(REG_DIGIT0 + row_index1_8 - 1U), line_value);
    }
    spi_write_chain(buf, n);
}

const char *max7219_wiring_banner(void)
{
    return "MAX7219 matrix (SPI1 PA5 CLK, PA7 DIN, PB0 CS; GND, 3V3 VCC)";
}

bool max7219_init(void)
{
    uint32_t row;

    spi_common_init_bus_pins();
    spi_common_init_max7219_cs_pin();
    spi_common_enable_spi1_master_mode0();
    /* Номинальная скорость SPI1 от APB2; для MAX7219 достаточно делителя по умолчанию */
    spi_common_set_baud_bits(3U); /* div 16 при типичном PCLK */

    write_all_devices(REG_SHUTDOWN, 0x00U);
    write_all_devices(REG_DISPTEST, 0x00U);
    write_all_devices(REG_DECODE, 0x00U);    /* матрица, не 7-сегмент */
    write_all_devices(REG_INTENSITY, 0x08U);
    write_all_devices(REG_SCANLIMIT, 0x07U); /* все 8 рядов */
    write_all_devices(REG_SHUTDOWN, 0x01U);  /* normal operation */

    for (row = 1U; row <= 8U; row++) {
        write_digit_row((uint8_t)row, 0x00U);
    }

    g_demo_col = 0U;
    return true;
}

void max7219_blank(void)
{
    uint32_t row;

    for (row = 1U; row <= 8U; row++) {
        write_digit_row((uint8_t)row, 0x00U);
    }
}

/**
 * Совмещает логический кадр (строки сверху вниз, бит MSB = левый пиксель) с тем, как строка
 * REG DIGIT трактуется многими китайскими MAX7219-матрицами: наш «верх» оказывается справа.
 * Поворот содержимого каждого 8×8 на 90° против часовой перед выводом.
 */
/** Зеркалирование строки модуля 8 точек по горизонтали (перестановка бит в байте). */
static uint8_t mirror_row_bits_u8(uint8_t b)
{
    b = (uint8_t)(((b >> 4) & 0x0FU) | ((b & 0x0FU) << 4));
    b = (uint8_t)(((b >> 2) & 0x33U) | ((b & 0x33U) << 2));
    b = (uint8_t)(((b >> 1) & 0x55U) | ((b & 0x55U) << 1));
    return b;
}

static void orient_chip_90_ccw(const uint8_t in_rows[8], uint8_t out_rows[8])
{
    uint32_t i;
    uint32_t j;

    for (j = 0U; j < 8U; j++) {
        out_rows[j] = 0U;
    }
    for (i = 0U; i < 8U; i++) {
        uint8_t row_byte = in_rows[i];
        for (j = 0U; j < 8U; j++) {
            uint32_t bit = ((uint32_t)row_byte >> (7U - j)) & 1U;
            if (bit == 0U) {
                continue;
            }
            {
                /** new[j][7-i] = old[i][j] — классический обход для поворота 90° против часовой */
                uint32_t nr = j;
                uint32_t nc = 7U - i;

                out_rows[nr] |= (uint8_t)(1U << (7U - nc));
            }
        }
    }
}

void max7219_blit_rows_u8(uint8_t const (*rows)[APP_MAX7219_NUM_DEVICES])
{
    uint32_t out_r;
    uint32_t dev;
    uint32_t n = (uint32_t)APP_MAX7219_NUM_DEVICES;
    /** До APP_MAX7219_NUM_DEVICES ≤ 8 (как в write_all_devices). */
    uint8_t oriented[8][8];

    if (n > 8U) {
        n = 8U;
    }
    for (dev = 0U; dev < n; dev++) {
        uint8_t slice_in[8];
        uint8_t slice_out[8];
        uint32_t rr;

        for (rr = 0U; rr < 8U; rr++) {
            slice_in[rr] = rows[rr][dev];
        }
        orient_chip_90_ccw(slice_in, slice_out);
        for (rr = 0U; rr < 8U; rr++) {
            oriented[rr][dev] = slice_out[rr];
        }
    }
    /*
     * Ранее зеркалировали по вертикали (подмена индекса строки) — ось оказалась не та.
     * Оставляем порядок DIGIT 0..7 как у oriented, а выравниваем «лево/право» по колонкам
     * внутри каждого 8×8: зеркалим биты в байте строки.
     */
    for (out_r = 0U; out_r < 8U; out_r++) {
        uint16_t packets[8];
        uint32_t i;

        for (i = 0U; i < n; i++) {
            uint8_t line = mirror_row_bits_u8(oriented[out_r][i]);

            packets[(n - 1U) - i] =
                pack_cmd((uint8_t)(REG_DIGIT0 + out_r), line);
        }
        spi_write_chain(packets, n);
    }
}

void max7219_demo_scan_tick(void)
{
    uint32_t row;
    uint32_t c = (uint32_t)g_demo_col;
    uint32_t dev = c / MATRIX_COLS;
    uint32_t local = c % MATRIX_COLS;
    uint8_t bit = (uint8_t)(1U << (7U - local));

    for (row = 1U; row <= 8U; row++) {
        uint16_t packets[8];
        uint32_t i;
        uint32_t n = (uint32_t)APP_MAX7219_NUM_DEVICES;

        if (n > 8U) {
            n = 8U;
        }
        for (i = 0U; i < n; i++) {
            packets[i] = pack_cmd(REG_NOOP, 0x00U);
        }
        packets[(n - 1U) - dev] = pack_cmd((uint8_t)(REG_DIGIT0 + row - 1U), bit);
        spi_write_chain(packets, n);
    }

    g_demo_col = (uint8_t)((c + 1U) % TOTAL_COLS);
}
