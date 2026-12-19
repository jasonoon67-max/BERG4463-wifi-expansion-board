#include "wifi_at.h"
#include "wifi_uart.h"
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#define WIFI_LINE_MAX 128

static UART_HandleTypeDef *wifi_huart;
static char     line[WIFI_LINE_MAX];
static uint16_t line_len;
static volatile int      final_pending;   /* got OK or ERROR */
static wifi_status_t     final_status;
static uint32_t          wind_count;
static wifi_rsp_hook_t rsp_hook;

void wifi_at_init(UART_HandleTypeDef *huart) { wifi_huart = huart; }

__weak void wifi_on_event(int id, const char *text)
{
    printf("[WIND %d] %s\r\n", id, text);
}

static void handle_line(const char *s)
{
    if (strncmp(s, "+WIND:", 6) == 0) {              /* asynchronous event */
        int id = atoi(s + 6);
        const char *t = strchr(s + 6, ':');
        wind_count++;
        wifi_on_event(id, t ? t + 1 : "");
    } else if (strcmp(s, "OK") == 0 || strcmp(s, "AT-S.OK") == 0) {
        final_status = WIFI_OK;         final_pending = 1;
    } else if (strncmp(s, "ERROR", 5) == 0 || strncmp(s, "AT-S.ERROR", 10) == 0) {
        final_status = WIFI_ERR_MODULE; final_pending = 1;
        printf("[ERR] %s\r\n", s);
    } else {                                           /* command output / echo */
        if (rsp_hook && rsp_hook(s)) return;           /* a module above took it */
        printf("[rsp] %s\r\n", s);
    }
}

void wifi_poll(void)
{
    uint8_t c;
    while (wifi_uart_read_byte(&c)) {
        if (c == '\n') {
            line[line_len] = '\0';
            if (line_len) handle_line(line);
            line_len = 0;
        } else if (c != '\r') {
            if (line_len < WIFI_LINE_MAX - 1) line[line_len++] = (char)c;
        }
    }
}

wifi_status_t wifi_send_cmd(const char *cmd)
{
    final_pending = 0;
    if (HAL_UART_Transmit(wifi_huart, (uint8_t *)cmd, strlen(cmd), 100) != HAL_OK)
        return WIFI_ERR_TX;
    if (HAL_UART_Transmit(wifi_huart, (uint8_t *)"\r", 1, 100) != HAL_OK)
        return WIFI_ERR_TX;
    return WIFI_OK;
}

wifi_status_t wifi_wait_response(uint32_t timeout_ms)
{
    uint32_t t0 = HAL_GetTick();
    while (!final_pending) {
        wifi_poll();
        if (HAL_GetTick() - t0 >= timeout_ms) return WIFI_ERR_TIMEOUT;
    }
    final_pending = 0;
    return final_status;
}

wifi_status_t wifi_cmd(const char *cmd, uint32_t timeout_ms)
{
    wifi_status_t st = wifi_send_cmd(cmd);
    return (st != WIFI_OK) ? st : wifi_wait_response(timeout_ms);
}

wifi_status_t wifi_reset(uint32_t timeout_ms)
{
    HAL_GPIO_WritePin(WIFI_RST_GPIO_Port, WIFI_RST_Pin, GPIO_PIN_RESET);
    HAL_Delay(10);                       /* RESETn low >= 5 ms */
    wifi_poll();                         /* drain old data */
    wind_count = 0; final_pending = 0; line_len = 0;
    HAL_GPIO_WritePin(WIFI_RST_GPIO_Port, WIFI_RST_Pin, GPIO_PIN_SET);

    uint32_t t0 = HAL_GetTick();
    while (wind_count == 0) {            /* first boot message */
        wifi_poll();
        if (HAL_GetTick() - t0 >= timeout_ms) return WIFI_ERR_TIMEOUT;
    }
    for (int i = 0; i < 5; i++)          /* prove the module answers AT */
        if (wifi_cmd("AT", 500) == WIFI_OK) return WIFI_OK;
    return WIFI_ERR_TIMEOUT;
}

void wifi_set_rsp_hook(wifi_rsp_hook_t cb) { rsp_hook = cb; }

wifi_status_t wifi_send_raw(const void *data, uint16_t len)
{
    return (HAL_UART_Transmit(wifi_huart, (uint8_t *)data, len, 200) == HAL_OK)
           ? WIFI_OK : WIFI_ERR_TX;
}
