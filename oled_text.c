/**
 * @file oled_text.c
 * @brief Растровый вывод символов в буфере `ssd1306_spi`; шрифт 5 столбцов × 8 бит высоты.
 *
 * Формат `oled_font5x7_data.inc`: 6-байтовый заголовок (совместимость с MicroView/OLED-библиотеками),
 * затем 256 глифов × 5 байт — каждый байт задаёт восемь пикселей по вертикали в столбце,
 * порядок бит совпадает с принятой упаковкой в байте Странице OLED (младшие биты — верхнее
 * содержание строки страницы).
 *
 * Юридическое замечание: данные массива вынесены в .inc под лицензией исходного репозитория
 * SparkFun/MicroView (GPLv3 при неизменении текста авторского заголовка в репозитории-источнике).
 * Для продукта без copyleft можно заменить файл на свой растр того же интервала столбцов.
 */

#include "oled_text.h"

#include <stddef.h>

#include "ssd1306_spi.h"

/** Пропуск перед первым глифом в таблице (font metadata). */
#define FONT_HDR_BYTES      6U
/** Байтов на столбец в каждой букве. */
#define FONT_GLYPH_STRIDE   5U
/** Видимые столбцы буквы (без промежутка между буквами). */
#define FONT_GLYPH_WIDTH    5U
/** Одна «пустая» колонка между глифами для читаемости. */
#define FONT_SPACE_COLS     1U
#define FONT_CHAR_STEP      (FONT_GLYPH_WIDTH + FONT_SPACE_COLS)

static const uint8_t s_font5x7[] = {
#include "oled_font5x7_data.inc"
};

static size_t fb_index(uint8_t page, unsigned int x)
{
    return (size_t)page * (size_t)SSD1306_SPI_WIDTH + (size_t)x;
}

/** Указатель на 5 байт данного символа; при выходе за границы — пробел ASCII 32. */
static const uint8_t *glyph_bytes(uint8_t code)
{
    size_t off = (size_t)FONT_HDR_BYTES + (size_t)code * (size_t)FONT_GLYPH_STRIDE;
    const size_t font_total = sizeof(s_font5x7);

    if ((off + (size_t)FONT_GLYPH_STRIDE) > font_total) {
        off = (size_t)FONT_HDR_BYTES + (size_t)' ' * (size_t)FONT_GLYPH_STRIDE;
    }
    return &s_font5x7[off];
}

uint8_t oled_text_char_step(void)
{
    return FONT_CHAR_STEP;
}

uint8_t oled_text_draw_char(uint8_t x, uint8_t page, char ch, bool inverted)
{
    unsigned int ci;
    uint8_t *fb = ssd1306_spi_fb_ptr();

    if (page >= SSD1306_SPI_PAGES) {
        return x;
    }

    const uint8_t *g = glyph_bytes((uint8_t)ch);
    for (ci = 0U; ci < FONT_GLYPH_WIDTH; ci++) {
        unsigned int xx = (unsigned int)x + ci;
        uint8_t b = g[ci];

        if (inverted) {
            b = (uint8_t)~b;
        }
        if (xx < SSD1306_SPI_WIDTH) {
            fb[fb_index(page, xx)] = b;
        }
    }

    {
        unsigned int si;
        uint8_t pad = inverted ? 0xFFU : 0x00U;

        for (si = 0U; si < FONT_SPACE_COLS; si++) {
            unsigned int xx = (unsigned int)x + FONT_GLYPH_WIDTH + si;

            if (xx < SSD1306_SPI_WIDTH) {
                fb[fb_index(page, xx)] = pad;
            }
        }
    }

    return (uint8_t)(x + FONT_CHAR_STEP);
}

uint8_t oled_text_draw_str(uint8_t x, uint8_t page, const char *str, bool inverted)
{
    uint8_t cx = x;

    if (str == NULL) {
        return cx;
    }
    while (*str != '\0') {
        /* Хотя бы один столбец глифа должен помещаться до x < WIDTH */
        if ((unsigned int)cx + (unsigned int)FONT_GLYPH_WIDTH > (unsigned int)SSD1306_SPI_WIDTH) {
            break;
        }
        cx = oled_text_draw_char(cx, page, *str, inverted);
        str++;
    }
    return cx;
}
