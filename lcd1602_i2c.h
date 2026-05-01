#ifndef LCD1602_I2C_H
#define LCD1602_I2C_H

#include <stdint.h>

void lcd1602_i2c_set_delay_cb(void (*delay_cb)(uint32_t));
void lcd1602_i2c_set_log_cb(void (*log_cb)(char));

void lcd1602_i2c_bus_init(void);
void lcd1602_i2c_scan_bus(void);

int lcd1602_i2c_autodetect_init(void);
int lcd1602_i2c_set_cursor(uint8_t col, uint8_t row);
int lcd1602_i2c_print(const char *s);
int lcd1602_i2c_print_window(const char *src, uint32_t start, uint32_t width, uint32_t src_len);

uint8_t lcd1602_i2c_get_addr(void);
uint32_t lcd1602_i2c_get_map_index(void);

#endif /* LCD1602_I2C_H */
