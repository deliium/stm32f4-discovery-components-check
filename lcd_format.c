/**
 * @file lcd_format.c
 * @brief Реализация фиксированного числового формата для LCD.
 */

#include "lcd_format.h"

#include <stdint.h>

void lcd_fmt_fixed5(char *o, int32_t v)
{
    uint32_t m;
    uint32_t w;
    uint32_t f;

    if (v < 0) {
        o[0] = '-';
        m = (uint32_t)(-(int64_t)v);
    } else {
        o[0] = ' ';
        m = (uint32_t)v;
    }

    w = m / 100U;
    f = m % 100U;
    if (w > 9U) {
        w = 9U;
        f = 99U;
    }

    o[1] = (char)('0' + w);
    o[2] = '.';
    o[3] = (char)('0' + (f / 10U));
    o[4] = (char)('0' + (f % 10U));
}

void lcd_fmt_line3_fixed5(char *out16, int32_t a, int32_t b, int32_t c)
{
    lcd_fmt_fixed5(out16 + 0U * LCD_FMT_FIELD_CHARS, a);
    lcd_fmt_fixed5(out16 + 1U * LCD_FMT_FIELD_CHARS, b);
    lcd_fmt_fixed5(out16 + 2U * LCD_FMT_FIELD_CHARS, c);
    out16[3U * LCD_FMT_FIELD_CHARS] = '\0';
}
