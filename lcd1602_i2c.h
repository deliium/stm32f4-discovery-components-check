/**
 * @file lcd1602_i2c.h
 * @brief HD44780 1602 через PCF8574 (или совместимый) по I2C1 (STM32F407, PB6/PB7).
 */

#ifndef LCD1602_I2C_H
#define LCD1602_I2C_H

#include <stdint.h>

/**
 * Задаёт функцию задержки для таймингов LCD (миллисекунды).
 * Должна быть установлена до @ref lcd1602_i2c_bus_init при необходимости точных пауз.
 */
void lcd1602_i2c_set_delay_cb(void (*delay_cb)(uint32_t));

/**
 * Лог по символу (например вывод в ITM). Может быть NULL.
 */
void lcd1602_i2c_set_log_cb(void (*log_cb)(char));

/** RCC/GPIO/I2C1: PB6=SCL, PB7=SDA, стандартный режим ~100 кГц (настройка под HCLK в .c). */
void lcd1602_i2c_bus_init(void);

/** Опрос адресов 0x03–0x77 и вывод списка через log callback. */
void lcd1602_i2c_scan_bus(void);

/**
 * Поиск PC8574 по типичным адресам 0x27/0x3F и перебор раскладки выводов к HD44780.
 * @return 1 если дисплей найден и проинициализирован
 */
int lcd1602_i2c_autodetect_init(void);

/** Установка позиции курсора (столбец 0–15, строка 0–1). */
int lcd1602_i2c_set_cursor(uint8_t col, uint8_t row);

/** Печать строки в кодировке ASCII (до завершающего 0). */
int lcd1602_i2c_print(const char *s);

/** Фрагмент длиной width из кольцевого буфера src (скользящее окно). */
int lcd1602_i2c_print_window(const char *src, uint32_t start, uint32_t width, uint32_t src_len);

/** Обнаруженный 7-битный адрес модуля LCD на шине. */
uint8_t lcd1602_i2c_get_addr(void);

/** Индекс таблицы соответствия бит PC8574 → RS/RW/E/D4–D7. */
uint32_t lcd1602_i2c_get_map_index(void);

/**
 * Доступ к другим устройствам на той же шине I2C1 (PB6/PB7).
 * @param addr7 7-битный адрес (например MPU-6050: 0x68 или 0x69).
 */
int lcd1602_i2c_bus_write_reg(uint8_t addr7, uint8_t reg, uint8_t val);
int lcd1602_i2c_bus_read_reg(uint8_t addr7, uint8_t reg, uint8_t *out);

#endif /* LCD1602_I2C_H */
