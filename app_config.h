/**
 * @file app_config.h
 * @brief Единая точка для параметров приложения (частота ядра, LCD, опции сборки).
 */

#ifndef APP_CONFIG_H
#define APP_CONFIG_H

/** Включить LCD1602 по I2C и опрос MPU на экране (0 — только минимальная логика в main). */
#define APP_ENABLE_LCD          1

/** Период обновления строк дисплея и опроса датчика, мс. */
#define APP_LCD_REFRESH_MS      250U

/**
 * Частота ядра для SysTick (Гц). На «голом» старте без PLL совпадает с HSI 16 МГц.
 * Если включите PLL в проекте — обновите это значение и тайминг I2C в lcd1602_i2c.c.
 */
#define APP_SYSCLK_HZ           16000000UL

#endif /* APP_CONFIG_H */
