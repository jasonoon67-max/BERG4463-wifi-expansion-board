#ifndef TEMP_SENSOR_H
#define TEMP_SENSOR_H
#include <stdbool.h>
#include <stdint.h>

/* Chip temperature in hundredths of a degree C (e.g. 3125 = 31.25 C). */
bool temp_read_cdeg(int32_t *cdeg);
#endif
