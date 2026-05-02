/**
 * @file lcd_mpu_view.c
 * @brief Две строки дисплея: аксель и гиро в компактном числовом виде.
 */

#include "lcd_mpu_view.h"

#include <stdint.h>

#include "lcd1602_i2c.h"
#include "lcd_format.h"

/** Префикс + три блока по @ref LCD_FMT_FIELD_CHARS + завершающий 0 */
#define LCD_MPU_LINE_BUFSIZ  (1U + 3U * LCD_FMT_FIELD_CHARS + 1U)

/**
 * Копирует не более LCD_FMT_COLS символов из text и дополняет пробелами справа.
 */
static void lcd_write_row_padded(uint8_t row, const char *text)
{
    char line[LCD_FMT_COLS + 1U];
    uint32_t i;
    uint32_t len;

    len = 0U;
    while ((len < LCD_FMT_COLS) && (text[len] != '\0')) {
        len++;
    }

    for (i = 0U; i < len; i++) {
        line[i] = text[i];
    }
    for (; i < LCD_FMT_COLS; i++) {
        line[i] = ' ';
    }
    line[LCD_FMT_COLS] = '\0';

    if (lcd1602_i2c_set_cursor(0U, row)) {
        (void)lcd1602_i2c_print(line);
    }
}

void lcd_mpu_view_update(const mpu6050_sample_t *sample)
{
    char line_a[LCD_MPU_LINE_BUFSIZ];
    char line_g[LCD_MPU_LINE_BUFSIZ];
    int32_t ax_mg;
    int32_t ay_mg;
    int32_t az_mg;
    int32_t gx_mdps;
    int32_t gy_mdps;
    int32_t gz_mdps;
    int32_t ax_cg;
    int32_t ay_cg;
    int32_t az_cg;
    int32_t gx_di;
    int32_t gy_di;
    int32_t gz_di;

    if (sample == 0) {
        return;
    }

    ax_mg = mpu6050_accel_thousandths_g(sample->ax);
    ay_mg = mpu6050_accel_thousandths_g(sample->ay);
    az_mg = mpu6050_accel_thousandths_g(sample->az);
    gx_mdps = mpu6050_gyro_thousandths_dps(sample->gx);
    gy_mdps = mpu6050_gyro_thousandths_dps(sample->gy);
    gz_mdps = mpu6050_gyro_thousandths_dps(sample->gz);

    ax_cg = (int32_t)((int64_t)ax_mg / 10LL);
    ay_cg = (int32_t)((int64_t)ay_mg / 10LL);
    az_cg = (int32_t)((int64_t)az_mg / 10LL);

    gx_di = (int32_t)((int64_t)gx_mdps / 1000LL);
    gy_di = (int32_t)((int64_t)gy_mdps / 1000LL);
    gz_di = (int32_t)((int64_t)gz_mdps / 1000LL);

    line_a[0U] = 'a';
    lcd_fmt_line3_fixed5(line_a + 1U, ax_cg, ay_cg, az_cg);
    line_g[0U] = 'g';
    lcd_fmt_line3_fixed5(line_g + 1U, gx_di, gy_di, gz_di);

    lcd_write_row_padded(0U, line_a);
    lcd_write_row_padded(1U, line_g);
}

void lcd_mpu_view_show_bus_error(void)
{
    lcd_write_row_padded(0U, "MPU6050 missing ");
    lcd_write_row_padded(1U, "check bus/pwr   ");
}
