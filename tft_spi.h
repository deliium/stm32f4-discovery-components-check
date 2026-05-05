/**
 * @file tft_spi.h
 * @brief SPI-драйвер TFT 240x320 (ILI9341-совместимый интерфейс).
 */

#ifndef TFT_SPI_H
#define TFT_SPI_H

#include <stdbool.h>
#include <stdint.h>

#define TFT_WIDTH   240U
#define TFT_HEIGHT  320U

/**
 * @brief Инициализирует GPIO/SPI1 и базовую последовательность ILI9341.
 *
 * @return true  Дисплей ответил на init-последовательность.
 * @return false Ошибка передачи по SPI.
 */
bool tft_spi_init(void);

/**
 * @brief Возвращает строку с текущей распиновкой/режимом драйвера.
 */
const char *tft_spi_banner_line(void);

/**
 * @brief Заливает весь экран цветом в формате RGB565.
 */
void tft_spi_fill_screen(uint16_t rgb565);

/**
 * @brief Рисует ASCII-текст фиксированным шрифтом 5x7.
 *
 * Автоперенос не выполняется: при достижении правой границы вывод останавливается.
 */
void tft_spi_draw_text(uint16_t x, uint16_t y, const char *text, uint16_t fg, uint16_t bg);

#endif /* TFT_SPI_H */
