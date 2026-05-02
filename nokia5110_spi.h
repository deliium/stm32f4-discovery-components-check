/**
 * @file nokia5110_spi.h
 * @brief Драйвер графического ЖК Nokia 5110 (PCD8544), 84×48, шина похожа на SPI.
 *
 * @par Память кадра (MCU)
 * Линейный буфер 504 байт: 6 горизонтальных полос по 8 пикселей по Y; в каждой полосе
 * 84 столбца. Индекс: `page * 84 + x`, где `page` ∈ [0,5], `x` ∈ [0,83].
 * Один байт — вертикальный столбец из 8 пикселей в этой полосе (как в типичных драйверах 5110).
 *
 * @par Железо (по умолчанию)
 * PA5 SCK, PA7 MOSI (или bit-bang на тех же пинах), PA4 CE (chip enable, активен LOW),
 * PB0 D/C, PC0 RST. Питание Vcc — 3.3 V или 5 V по даташиту модуля; логика от STM32 3.3 V.
 *
 * После изменения буфера вызовите nokia5110_spi_flush(), чтобы обновить RAM PCD8544.
 */

#ifndef NOKIA5110_SPI_H
#define NOKIA5110_SPI_H

#include <stdbool.h>
#include <stdint.h>

#define NOKIA5110_SPI_WIDTH   84U
#define NOKIA5110_SPI_HEIGHT  48U
#define NOKIA5110_SPI_PAGES   6U
#define NOKIA5110_SPI_BUFLEN  ((NOKIA5110_SPI_WIDTH * NOKIA5110_SPI_HEIGHT) / 8U)

bool nokia5110_spi_display_init(void);

/** Короткая строка для ITM: модель и контроллер. */
const char *nokia5110_spi_banner_line(void);

void nokia5110_spi_fb_clear(uint8_t fill_byte);

void nokia5110_spi_fb_set_byte(uint8_t page, uint8_t x, uint8_t v);

uint8_t *nokia5110_spi_fb_ptr(void);

/** Переслать весь буфер в дисплей (см. APP_NOKIA5110_FLUSH_STREAM504 в app_config.h). */
void nokia5110_spi_flush(void);

#endif /* NOKIA5110_SPI_H */
