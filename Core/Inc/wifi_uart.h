#ifndef WIFI_UART_H
#define WIFI_UART_H
#include "main.h"
#include <stdint.h>
#include <stdbool.h>

void     wifi_uart_init(UART_HandleTypeDef *huart);
bool     wifi_uart_read_byte(uint8_t *b);            /* false if empty */
void     wifi_uart_on_rx_event(UART_HandleTypeDef *huart, uint16_t size);
void     wifi_uart_on_error(UART_HandleTypeDef *huart);
uint32_t wifi_uart_overflow_count(void);
uint32_t wifi_uart_error_count(void);
#endif
