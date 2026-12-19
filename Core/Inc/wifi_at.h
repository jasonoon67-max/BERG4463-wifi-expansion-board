#ifndef WIFI_AT_H
#define WIFI_AT_H
#include "main.h"
#include <stdint.h>

typedef enum {
    WIFI_OK = 0,
    WIFI_ERR_TIMEOUT,   /* no OK/ERROR within the timeout */
    WIFI_ERR_MODULE,    /* module answered ERROR */
    WIFI_ERR_TX         /* UART transmit failed */
} wifi_status_t;

void          wifi_at_init(UART_HandleTypeDef *huart);
void          wifi_poll(void);                          /* call often */
wifi_status_t wifi_send_cmd(const char *cmd);           /* sends cmd + CR */
wifi_status_t wifi_wait_response(uint32_t timeout_ms);  /* waits OK / ERROR */
wifi_status_t wifi_cmd(const char *cmd, uint32_t timeout_ms);
wifi_status_t wifi_reset(uint32_t timeout_ms);          /* GPIO reset + boot wait */

typedef int (*wifi_rsp_hook_t)(const char *line);       /* return 1 = consumed */
void          wifi_set_rsp_hook(wifi_rsp_hook_t cb);
wifi_status_t wifi_send_raw(const void *data, uint16_t len);   /* no CR added */

void wifi_on_event(int id, const char *text);           /* weak hook for +WIND */
#endif
