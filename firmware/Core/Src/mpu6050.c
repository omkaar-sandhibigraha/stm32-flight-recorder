#include "mpu6050.h"

#define MPU6050_ADDR       (0x68U << 1U)
#define REG_GYRO_CONFIG    0x1BU
#define REG_ACCEL_CONFIG   0x1CU
#define REG_ACCEL_XOUT_H   0x3BU
#define REG_GYRO_XOUT_H    0x43U
#define REG_PWR_MGMT_1     0x6BU
#define REG_WHO_AM_I       0x75U

/* Retries up to 3 times on I2C error; never hangs */
imu_err_t imu_read_regs(I2C_HandleTypeDef *hi2c, uint8_t reg, uint8_t *buf, uint16_t len)
{
    if (hi2c == NULL || buf == NULL || len == 0U) {
        return IMU_ERR_PARAM;
    }

    HAL_StatusTypeDef st = HAL_ERROR;
    for (int attempt = 0; attempt < 3; attempt++) {
        st = HAL_I2C_Mem_Read(hi2c, MPU6050_ADDR, reg, I2C_MEMADD_SIZE_8BIT, buf, len, 20U);
        if (st == HAL_OK) {
            return IMU_OK;
        }
        /* Short recovery on transient glitch */
        if (st == HAL_BUSY) {
            HAL_I2C_DeInit(hi2c);
            HAL_I2C_Init(hi2c);
        }
    }
    return (st == HAL_TIMEOUT) ? IMU_ERR_TIMEOUT : IMU_ERR_I2C;
}

imu_err_t mpu6050_init(I2C_HandleTypeDef *hi2c)
{
    uint8_t who = 0U;
    imu_err_t err = imu_read_regs(hi2c, REG_WHO_AM_I, &who, 1U);
    if (err != IMU_OK) return err;
    if (who != 0x68U) return IMU_ERR_WHOAMI;

    uint8_t zero = 0x00U;
    if (HAL_I2C_Mem_Write(hi2c, MPU6050_ADDR, REG_PWR_MGMT_1,   1U, &zero, 1U, 20U) != HAL_OK) return IMU_ERR_I2C;
    if (HAL_I2C_Mem_Write(hi2c, MPU6050_ADDR, REG_ACCEL_CONFIG, 1U, &zero, 1U, 20U) != HAL_OK) return IMU_ERR_I2C;
    if (HAL_I2C_Mem_Write(hi2c, MPU6050_ADDR, REG_GYRO_CONFIG,  1U, &zero, 1U, 20U) != HAL_OK) return IMU_ERR_I2C;
    return IMU_OK;
}

static int16_t join_i16(uint8_t hi, uint8_t lo)
{
    return (int16_t)(((uint16_t)hi << 8U) | (uint16_t)lo);
}

imu_err_t mpu6050_read(I2C_HandleTypeDef *hi2c, imu_data_t *out)
{
    uint8_t raw_a[6];
    uint8_t raw_g[6];
    imu_err_t err;

    err = imu_read_regs(hi2c, REG_ACCEL_XOUT_H, raw_a, 6U);
    if (err != IMU_OK) return err;
    err = imu_read_regs(hi2c, REG_GYRO_XOUT_H, raw_g, 6U);
    if (err != IMU_OK) return err;

    /* Integer scaling avoids float printf (newlib-nano omits %f by default) */
    out->ax_mg   = ((int32_t)join_i16(raw_a[0], raw_a[1]) * 1000) / 16384;
    out->ay_mg   = ((int32_t)join_i16(raw_a[2], raw_a[3]) * 1000) / 16384;
    out->az_mg   = ((int32_t)join_i16(raw_a[4], raw_a[5]) * 1000) / 16384;

    out->gx_mdps = ((int32_t)join_i16(raw_g[0], raw_g[1]) * 1000) / 131;
    out->gy_mdps = ((int32_t)join_i16(raw_g[2], raw_g[3]) * 1000) / 131;
    out->gz_mdps = ((int32_t)join_i16(raw_g[4], raw_g[5]) * 1000) / 131;
    return IMU_OK;
}
