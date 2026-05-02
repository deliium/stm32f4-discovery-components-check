/**
 * @file lcd_format.h
 * @brief Фиксированное текстовое представление чисел для HD44780 16×2.
 */

#ifndef LCD_FORMAT_H
#define LCD_FORMAT_H

#include <stdint.h>

/** Число символов в строке LCD (типовой модуль 1602). */
#define LCD_FMT_COLS         16U

/** Длина одного числа в фиксированном формате (например ` -1.23`). */
#define LCD_FMT_FIELD_CHARS  5U

/**
 * Печатает ровно 5 символов: ('-' или пробел)(одна цифра).(две цифры).
 * @param o буфер не менее 5 байт
 * @param v_signed_centum знаковые сотые отображаемой величины (значение ×100 в числе)
 */
void lcd_fmt_fixed5(char *o, int32_t v_signed_centum);

/**
 * Три поля подряд без разделителей (15 символов) + '\\0' на позиции [15].
 */
void lcd_fmt_line3_fixed5(char *out16, int32_t a, int32_t b, int32_t c);

#endif /* LCD_FORMAT_H */
