#ifndef BMP280_H
#define BMP280_H

#include "stm32f4xx_hal.h"
#include <stdint.h>

typedef struct {
    int32_t temp_c_x100;  /* 2543 = 25.43 C */
    int32_t press_pa;     /* 101325 = 1013.25 hPa */
    int32_t alt_cm;       /* altitude in cm (relative to p0 = 101325 Pa) */
} bmp280_data_t;

HAL_StatusTypeDef bmp280_init(I2C_HandleTypeDef *hi2c, uint8_t addr_7bit);
HAL_StatusTypeDef bmp280_read(I2C_HandleTypeDef *hi2c, uint8_t addr_7bit, bmp280_data_t *out);

#endif /* BMP280_H */
