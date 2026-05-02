/**
 * @file mpu6050.c
 * @brief Драйвер MPU-6050 для общего I2C с модулем LCD.
 */

#include "mpu6050.h"

#include <stdint.h>

#include "lcd1602_i2c.h"

#define MPU6050_REG_WHO_AM_I       0x75U
#define MPU6050_REG_PWR_MGMT_1     0x6BU
#define MPU6050_REG_GYRO_CONFIG    0x1BU
#define MPU6050_REG_ACCEL_CONFIG   0x1CU
#define MPU6050_REG_ACCEL_XOUT_H   0x3BU
#define MPU6050_REG_GYRO_XOUT_H    0x43U
#define MPU6050_EXPECT_WHO_AM_I    0x68U

#define MPU6050_LSB_PER_G          16384L
#define MPU6050_LSB_PER_DPS        131L

#define MPU6050_FS_GYRO_250DPS     0x00U
#define MPU6050_FS_ACCEL_2G        0x00U

static uint8_t s_addr7;
static unsigned int s_ready;

static int read_i16(uint8_t reg_h, int16_t *out)
{
    uint8_t hi;
    uint8_t lo;

    if ((s_ready == 0U) || (out == 0)) {
        return 0;
    }
    if (!lcd1602_i2c_bus_read_reg(s_addr7, reg_h, &hi)) {
        return 0;
    }
    if (!lcd1602_i2c_bus_read_reg(s_addr7, (uint8_t)(reg_h + 1U), &lo)) {
        return 0;
    }
    *out = (int16_t)(((uint16_t)hi << 8U) | (uint16_t)lo);
    return 1;
}

int mpu6050_init(void)
{
    static const uint8_t cand[] = { 0x68U, 0x69U };
    uint32_t i;
    uint8_t who;

    s_ready = 0U;

    for (i = 0U; i < (sizeof(cand) / sizeof(cand[0])); i++) {
        if (!lcd1602_i2c_bus_read_reg(cand[i], MPU6050_REG_WHO_AM_I, &who)) {
            continue;
        }
        if (who != MPU6050_EXPECT_WHO_AM_I) {
            continue;
        }
        s_addr7 = cand[i];
        if (!lcd1602_i2c_bus_write_reg(s_addr7, MPU6050_REG_PWR_MGMT_1, 0x00U)) {
            return 0;
        }
        if (!lcd1602_i2c_bus_write_reg(s_addr7, MPU6050_REG_GYRO_CONFIG,
                MPU6050_FS_GYRO_250DPS)) {
            return 0;
        }
        if (!lcd1602_i2c_bus_write_reg(s_addr7, MPU6050_REG_ACCEL_CONFIG,
                MPU6050_FS_ACCEL_2G)) {
            return 0;
        }
        s_ready = 1U;
        return 1;
    }
    return 0;
}

int mpu6050_is_ready(void)
{
    return (int)s_ready;
}

uint8_t mpu6050_i2c_addr7(void)
{
    return s_addr7;
}

int mpu6050_read_sample(mpu6050_sample_t *s)
{
    if ((s_ready == 0U) || (s == 0)) {
        return 0;
    }

    if (!read_i16(MPU6050_REG_ACCEL_XOUT_H, &s->ax)) {
        return 0;
    }
    if (!read_i16((uint8_t)(MPU6050_REG_ACCEL_XOUT_H + 2U), &s->ay)) {
        return 0;
    }
    if (!read_i16((uint8_t)(MPU6050_REG_ACCEL_XOUT_H + 4U), &s->az)) {
        return 0;
    }
    if (!read_i16(MPU6050_REG_GYRO_XOUT_H, &s->gx)) {
        return 0;
    }
    if (!read_i16((uint8_t)(MPU6050_REG_GYRO_XOUT_H + 2U), &s->gy)) {
        return 0;
    }
    if (!read_i16((uint8_t)(MPU6050_REG_GYRO_XOUT_H + 4U), &s->gz)) {
        return 0;
    }
    return 1;
}

int32_t mpu6050_accel_thousandths_g(int16_t raw)
{
    int64_t p = ((int64_t)raw * 1000L) / MPU6050_LSB_PER_G;

    return (int32_t)p;
}

int32_t mpu6050_gyro_thousandths_dps(int16_t raw)
{
    int64_t p = ((int64_t)raw * 1000L) / MPU6050_LSB_PER_DPS;

    return (int32_t)p;
}
