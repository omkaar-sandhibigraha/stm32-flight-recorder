#ifndef MPU6050_H
#define MPU6050_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

typedef enum {
    IMU_OK = 0,
    IMU_ERR_WHOAMI,
    IMU_ERR_I2C,
    IMU_ERR_TIMEOUT,
    IMU_ERR_PARAM
} imu_err_t;

typedef struct {
    int32_t ax_mg;    /* milli-g (1000 = +1 g) */
    int32_t ay_mg;
    int32_t az_mg;
    int32_t gx_mdps;  /* milli-deg/s (1000 = +1 deg/s) */
    int32_t gy_mdps;
    int32_t gz_mdps;
} imu_data_t;

imu_err_t mpu6050_init(I2C_HandleTypeDef *hi2c);
imu_err_t imu_read_regs(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t *buf, uint16_t len);
imu_err_t mpu6050_read(I2C_HandleTypeDef *hi2c, imu_data_t *out);

#endif /* MPU6050_H */
