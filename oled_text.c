/**
 * @file oled_text.c
 * @brief Растр 5×7 + один столбец зазора между символами; данные шрифта в oled_font5x7_data.inc.
 *
 * Каждый байт глифа описывает один вертикальный столбец из 8 пикселей в текущей полосе page
 * (младший бит — верх полосы в духе MicroView/SparkFun; согласовано с драйвером Nokia 5110).
 */

#include "oled_text.h"

#include <stddef.h>

#include "nokia5110_spi.h"

#define FONT_HDR_BYTES    6U
#define FONT_GLYPH_STRIDE 5U
#define FONT_GLYPH_WIDTH  5U
#define FONT_SPACE_COLS   1U
#define FONT_CHAR_STEP    (FONT_GLYPH_WIDTH + FONT_SPACE_COLS)

static const uint8_t s_font5x7[] = {
#include "oled_font5x7_data.inc"
};

static size_t fb_index(uint8_t page, unsigned int x)
{
    return (size_t)page * (size_t)NOKIA5110_SPI_WIDTH + (size_t)x;
}

static const uint8_t *glyph_lookup(uint8_t code)
{
    size_t off = (size_t)FONT_HDR_BYTES + (size_t)code * (size_t)FONT_GLYPH_STRIDE;
    const size_t font_total = sizeof(s_font5x7);

    if ((off + (size_t)FONT_GLYPH_STRIDE) > font_total) {
        off = (size_t)FONT_HDR_BYTES + (size_t)' ' * (size_t)FONT_GLYPH_STRIDE;
    }
    return &s_font5x7[off];
}

static void draw_glyph_columns(uint8_t x, uint8_t page, const uint8_t *g, bool inverted)
{
    unsigned int ci;
    uint8_t *fb = nokia5110_spi_fb_ptr();

    for (ci = 0U; ci < FONT_GLYPH_WIDTH; ci++) {
        unsigned int xx = (unsigned int)x + ci;
        uint8_t b = g[ci];

        if (inverted) {
            b = (uint8_t)~b;
        }
        if (xx < NOKIA5110_SPI_WIDTH) {
            fb[fb_index(page, xx)] = b;
        }
    }
}

static void draw_trailing_space(uint8_t x, uint8_t page, bool inverted)
{
    unsigned int si;
    uint8_t *fb = nokia5110_spi_fb_ptr();
    uint8_t pad = inverted ? 0xFFU : 0x00U;

    for (si = 0U; si < FONT_SPACE_COLS; si++) {
        unsigned int xx = (unsigned int)x + FONT_GLYPH_WIDTH + si;

        if (xx < NOKIA5110_SPI_WIDTH) {
            fb[fb_index(page, xx)] = pad;
        }
    }
}

uint8_t oled_text_char_step(void)
{
    return FONT_CHAR_STEP;
}

uint8_t oled_text_draw_char(uint8_t x, uint8_t page, char ch, bool inverted)
{
    if (page >= NOKIA5110_SPI_PAGES) {
        return x;
    }

    draw_glyph_columns(x, page, glyph_lookup((uint8_t)ch), inverted);
    draw_trailing_space(x, page, inverted);

    return (uint8_t)(x + FONT_CHAR_STEP);
}

uint8_t oled_text_draw_str(uint8_t x, uint8_t page, const char *str, bool inverted)
{
    uint8_t cx = x;

    if (str == NULL) {
        return cx;
    }
    while (*str != '\0') {
        if ((unsigned int)cx + (unsigned int)FONT_GLYPH_WIDTH > (unsigned int)NOKIA5110_SPI_WIDTH) {
            break;
        }
        cx = oled_text_draw_char(cx, page, *str, inverted);
        str++;
    }
    return cx;
}
