#include "main.h"
#include "temp_sensor.h"

extern ADC_HandleTypeDef hadc1;

/* DS10314 Table 72, p120: raw ADC values at 30 C and 110 C, VDDA = 3.3 V */
#define TS_CAL1 (*(volatile const uint16_t *)0x1FFF7A2C)
#define TS_CAL2 (*(volatile const uint16_t *)0x1FFF7A2E)

bool temp_read_cdeg(int32_t *cdeg)
{
    if (HAL_ADC_Start(&hadc1) != HAL_OK) return false;
    if (HAL_ADC_PollForConversion(&hadc1, 10) != HAL_OK) {
        HAL_ADC_Stop(&hadc1);
        return false;
    }
    int32_t raw = (int32_t)HAL_ADC_GetValue(&hadc1);
    HAL_ADC_Stop(&hadc1);

    int32_t c1 = TS_CAL1, c2 = TS_CAL2;
    /* Straight line through (c1, 30 C) and (c2, 110 C), in 0.01 C units */
    *cdeg = 3000 + (raw - c1) * 8000 / (c2 - c1);
    return true;
}
