/**
 * @file main.c
 * @brief Точка входа: инициализация периферии, цикл отображения MPU-6050 на LCD и стартовые логи ITM.
 *
 * @see README.md — схема подключения I2C, GY-521, дисплей 1602.
 */

#include <stdint.h>

#include "app_config.h"
#include "itm_trace.h"
#include "lcd_mpu_view.h"
#include "lcd1602_i2c.h"
#include "mpu6050.h"
#include "timebase.h"

static void print_boot_banner(void)
{
    itm_trace_puts("STM32F4-DISCO (F407) ITM online\r\nHCLK=");
    itm_trace_print_u32((uint32_t)APP_SYSCLK_HZ);
    itm_trace_puts("\r\n");
}

int main(void)
{
    unsigned int lcd_ok = 0U;

    itm_trace_init();
    timebase_init((uint32_t)APP_SYSCLK_HZ);

    lcd1602_i2c_bus_init();

#if APP_ENABLE_LCD
    lcd1602_i2c_set_delay_cb(timebase_delay_ms);
    lcd1602_i2c_set_log_cb(itm_trace_putchar);
    lcd1602_i2c_scan_bus();
    if (lcd1602_i2c_autodetect_init()) {
        lcd_ok = 1U;
    }
#endif

    if (mpu6050_init()) {
        itm_trace_puts("GY-521 (MPU-6050) at ");
        itm_trace_print_hex_u8(mpu6050_i2c_addr7());
        itm_trace_puts(" scales ±2g ±250dps\r\n");
    } else {
        itm_trace_puts("GY-521 (MPU-6050) not found (WHO_AM_I) on I2C1 PB6/PB7\r\n");
    }

    print_boot_banner();

    while (1) {
#if APP_ENABLE_LCD
        if ((lcd_ok != 0U) && mpu6050_is_ready()) {
            mpu6050_sample_t sample;

            if (mpu6050_read_sample(&sample)) {
                lcd_mpu_view_update(&sample);
            }
        } else if ((lcd_ok != 0U) && !mpu6050_is_ready()) {
            lcd_mpu_view_show_bus_error();
        }
#endif

#if APP_ENABLE_LCD
        timebase_delay_ms(APP_LCD_REFRESH_MS);
#else
        timebase_delay_ms(1000U);
#endif
    }
}
