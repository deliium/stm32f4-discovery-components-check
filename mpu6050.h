/**
 * @file mpu6050.h
 * @brief GY-521 (MPU-6050) по I2C: инициализация, чтение, перевод в физические единицы.
 *
 * I2C-обмен использует низкоуровневые вызовы @ref lcd1602_i2c_bus_read_reg / write_reg
 * (общая шина I2C1).
 */

#ifndef MPU6050_H
#define MPU6050_H

#include <stdint.h>

/** Один замер шести осей (сырые 16-битные слова из регистров). */
typedef struct {
    int16_t ax; /**< ACCEL_XOUT */
    int16_t ay; /**< ACCEL_YOUT */
    int16_t az; /**< ACCEL_ZOUT */
    int16_t gx; /**< GYRO_XOUT */
    int16_t gy; /**< GYRO_YOUT */
    int16_t gz; /**< GYRO_ZOUT */
} mpu6050_sample_t;

/**
 * Ищет MPU-6050 на шине (0x68/0x69), будит, задаёт ±2 g и ±250 °/s.
 * @return 1 при успехе, 0 если устройство не отозвалось
 */
int mpu6050_init(void);

/** @return 1 если @ref mpu6050_init завершился успешно */
int mpu6050_is_ready(void);

/** 7-битный I2C-адрес после успешного init (для логов). */
uint8_t mpu6050_i2c_addr7(void);

/**
 * Считывает все шесть осей подряд.
 * @return 1 при успехе, 0 при ошибке I2C или если датчик не инициализирован
 */
int mpu6050_read_sample(mpu6050_sample_t *s);

/**
 * Переводит сырой код акселерометра в тысячные доли g (1000 = 1.000 g) при ±2 g.
 */
int32_t mpu6050_accel_thousandths_g(int16_t raw);

/**
 * Переводит сырой код гироскопа в тысячные доли °/с при ±250 °/с.
 */
int32_t mpu6050_gyro_thousandths_dps(int16_t raw);

#endif /* MPU6050_H */
