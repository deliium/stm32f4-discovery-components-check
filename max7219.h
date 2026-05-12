#ifndef MAX7219_H
#define MAX7219_H

#include <stdbool.h>
#include <stdint.h>

#include "app_config.h"

bool max7219_init(void);
void max7219_blank(void);

/**
 * Вывести кадр 8 строк по ширине цепочки (бит MSB = левый LED на модуле).
 * rows[r][d] — строка r (0 сверху), модуль d (0 = колонки 0–7 всей ширины).
 */
void max7219_blit_rows_u8(uint8_t const (*rows)[APP_MAX7219_NUM_DEVICES]);

/**
 * Простое демо: один «бегущий» столбец на всей матрице (по всем устройствам в цепочке).
 */
void max7219_demo_scan_tick(void);

const char *max7219_wiring_banner(void);

#endif /* MAX7219_H */
