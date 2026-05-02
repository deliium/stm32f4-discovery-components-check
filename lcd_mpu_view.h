/**
 * @file lcd_mpu_view.h
 * @brief Отображение показаний MPU-6050 на LCD1602 в принятом формате строк.
 */

#ifndef LCD_MPU_VIEW_H
#define LCD_MPU_VIEW_H

#include "mpu6050.h"

/**
 * Обновляет экран: строка 0 — префикс 'a' + три компонента g;
 * строка 1 — префикс 'g' + три компонента °/с (на экране ×100, см. README).
 */
void lcd_mpu_view_update(const mpu6050_sample_t *sample);

/**
 * Сообщение об отсутствии датчика (LCD найден, MPU — нет).
 */
void lcd_mpu_view_show_bus_error(void);

#endif /* LCD_MPU_VIEW_H */
