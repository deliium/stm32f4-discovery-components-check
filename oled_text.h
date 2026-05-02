/**
 * @file oled_text.h
 * @brief Рисование моноширинного ASCII 5×7 в буфере nokia5110_spi.
 *
 * Координата @a page — номер полосы высотой 8 пикселей (0…NOKIA5110_SPI_PAGES-1).
 * @a x — столбец слева направо (0…ширина_экрана-1).
 */

#ifndef OLED_TEXT_H
#define OLED_TEXT_H

#include <stdbool.h>
#include <stdint.h>

/**
 * Нарисовать один символ. @a inverted — инвертировать биты глифа (тёмный ↔ светлый).
 * @returns x следующего символа (текущая + шаг, см. oled_text_char_step).
 */
uint8_t oled_text_draw_char(uint8_t x, uint8_t page, char ch, bool inverted);

/** Строка до конца экрана или до '\0'; не переносит слова. */
uint8_t oled_text_draw_str(uint8_t x, uint8_t page, const char *str, bool inverted);

/** Горизонтальный шаг одного символа (ширина глифа + зазор), пикселей. */
uint8_t oled_text_char_step(void);

#endif /* OLED_TEXT_H */
