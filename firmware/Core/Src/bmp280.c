#include "bmp280.h"
#include <math.h>

static uint16_t dig_T1;
static int16_t  dig_T2, dig_T3;
static uint16_t dig_P1;
static int16_t  dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
static int32_t  t_fine;

static uint16_t le_u16(const uint8_t *p) { return (uint16_t)(((uint16_t)p[1] << 8U) | p[0]); }
static int16_t  le_s16(const uint8_t *p) { return (int16_t)le_u16(p); }

HAL_StatusTypeDef bmp280_init(I2C_HandleTypeDef *hi2c, uint8_t addr_7bit)
{
    uint16_t addr = (uint16_t)(addr_7bit << 1U);
    uint8_t id = 0U;
    if (HAL_I2C_Mem_Read(hi2c, addr, 0xD0U, 1U, &id, 1U, 20U) != HAL_OK) return HAL_ERROR;
    if (id != 0x58U && id != 0x60U) return HAL_ERROR;

    uint8_t cal[24];
    if (HAL_I2C_Mem_Read(hi2c, addr, 0x88U, 1U, cal, 24U, 50U) != HAL_OK) return HAL_ERROR;

    dig_T1 = le_u16(&cal[0]);  dig_T2 = le_s16(&cal[2]);  dig_T3 = le_s16(&cal[4]);
    dig_P1 = le_u16(&cal[6]);  dig_P2 = le_s16(&cal[8]);  dig_P3 = le_s16(&cal[10]);
    dig_P4 = le_s16(&cal[12]); dig_P5 = le_s16(&cal[14]); dig_P6 = le_s16(&cal[16]);
    dig_P7 = le_s16(&cal[18]); dig_P8 = le_s16(&cal[20]); dig_P9 = le_s16(&cal[22]);

    /* Normal mode, x1 temp, x1 press */
    uint8_t ctrl = 0x27U;
    return HAL_I2C_Mem_Write(hi2c, addr, 0xF4U, 1U, &ctrl, 1U, 20U);
}

/* Bosch datasheet 32-bit integer compensation formulas */
static int32_t compensate_T(int32_t adc_T)
{
    int32_t var1 = ((((adc_T >> 3) - ((int32_t)dig_T1 << 1))) * ((int32_t)dig_T2)) >> 11;
    int32_t var2 = (((((adc_T >> 4) - ((int32_t)dig_T1)) * ((adc_T >> 4) - ((int32_t)dig_T1))) >> 12) * ((int32_t)dig_T3)) >> 14;
    t_fine = var1 + var2;
    return (t_fine * 5 + 128) >> 8; /* Returns degC * 100 */
}

static uint32_t compensate_P(int32_t adc_P)
{
    int32_t var1 = (t_fine >> 1) - 64000;
    int32_t var2 = (((var1 >> 2) * (var1 >> 2)) >> 11) * ((int32_t)dig_P6);
    var2 = var2 + ((var1 * ((int32_t)dig_P5)) << 1);
    var2 = (var2 >> 2) + (((int32_t)dig_P4) << 16);
    var1 = (((dig_P3 * (((var1 >> 2) * (var1 >> 2)) >> 13)) >> 3) + ((((int32_t)dig_P2) * var1) >> 1)) >> 18;
    var1 = ((((32768 + var1)) * ((int32_t)dig_P1)) >> 15);
    if (var1 == 0) return 0U;

    uint32_t p = (((uint32_t)(((int32_t)1048576) - adc_P) - (uint32_t)(var2 >> 12))) * 3125U;
    if (p < 0x80000000U) {
        p = (p << 1) / (uint32_t)var1;
    } else {
        p = (p / (uint32_t)var1) * 2U;
    }
    var1 = (((int32_t)dig_P9) * ((int32_t)(((p >> 3) * (p >> 3)) >> 13))) >> 12;
    var2 = (((int32_t)(p >> 2)) * ((int32_t)dig_P8)) >> 13;
    p = (uint32_t)((int32_t)p + ((var1 + var2 + dig_P7) >> 4));
    return p; /* Pa */
}

HAL_StatusTypeDef bmp280_read(I2C_HandleTypeDef *hi2c, uint8_t addr_7bit, bmp280_data_t *out)
{
    uint8_t raw[6];
    if (HAL_I2C_Mem_Read(hi2c, (uint16_t)(addr_7bit << 1U), 0xF7U, 1U, raw, 6U, 20U) != HAL_OK) {
        return HAL_ERROR;
    }
    int32_t adc_P = ((int32_t)raw[0] << 12) | ((int32_t)raw[1] << 4) | ((int32_t)raw[2] >> 4);
    int32_t adc_T = ((int32_t)raw[3] << 12) | ((int32_t)raw[4] << 4) | ((int32_t)raw[5] >> 4);

    out->temp_c_x100 = compensate_T(adc_T);
    out->press_pa    = (int32_t)compensate_P(adc_P);

    /* h = 44330 * (1 - (p / p0)^(1 / 5.255)) */
    double alt_m = 44330.0 * (1.0 - pow((double)out->press_pa / 101325.0, 1.0 / 5.255));
    out->alt_cm  = (int32_t)(alt_m * 100.0);
    return HAL_OK;
}
