#include "wifi_uart.h"

#define RX_BUF_SIZE   1024
#define RX_MARGIN      256   /* DMA can run up to half a buffer past the last event */

static UART_HandleTypeDef *wifi_huart;
static uint8_t rx_buf[RX_BUF_SIZE];
static volatile uint32_t rx_written;   /* total bytes DMA delivered (counted at events) */
static uint32_t rx_read;               /* total bytes consumed */
static uint16_t last_pos;
static volatile uint32_t overflow_cnt, error_cnt;

void wifi_uart_init(UART_HandleTypeDef *h)
{
    wifi_huart = h;
    rx_written = rx_read = 0;
    last_pos = 0;
    HAL_UARTEx_ReceiveToIdle_DMA(h, rx_buf, RX_BUF_SIZE);
}

void wifi_uart_on_rx_event(UART_HandleTypeDef *h, uint16_t size)
{
    if (h != wifi_huart) return;
    uint16_t pos = size % RX_BUF_SIZE;
    rx_written += (uint16_t)((pos + RX_BUF_SIZE - last_pos) % RX_BUF_SIZE);
    last_pos = pos;
}

bool wifi_uart_read_byte(uint8_t *b)
{
    uint32_t w = rx_written;
    uint32_t unread = w - rx_read;
    if (unread == 0) return false;
    if (unread > RX_BUF_SIZE - RX_MARGIN) {            /* DMA is about to lap us */
        overflow_cnt++;
        rx_read = w - (RX_BUF_SIZE - RX_MARGIN);       /* keep newest safe bytes */
    }
    *b = rx_buf[rx_read % RX_BUF_SIZE];
    rx_read++;
    return true;
}

void wifi_uart_on_error(UART_HandleTypeDef *h)         /* e.g. UART overrun (ORE) */
{
    if (h != wifi_huart) return;
    error_cnt++;
    rx_written = rx_read = 0;  last_pos = 0;           /* restart cleanly */
    HAL_UARTEx_ReceiveToIdle_DMA(h, rx_buf, RX_BUF_SIZE);
}

uint32_t wifi_uart_overflow_count(void) { return overflow_cnt; }
uint32_t wifi_uart_error_count(void)    { return error_cnt; }
