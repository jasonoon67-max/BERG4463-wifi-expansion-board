#ifndef WIFI_SOCK_H
#define WIFI_SOCK_H
#include <stdint.h>
#include "wifi_at.h"
#include <stdbool.h>

void          wifi_sock_init(void);
wifi_status_t wifi_sock_open(const char *host, uint16_t port, int *id);  /* TCP */
wifi_status_t wifi_sock_send(int id, const char *data, uint16_t len);
wifi_status_t wifi_sock_close(int id);
void          wifi_sock_service(void);                 /* call from the main loop */
void          wifi_sock_on_wind(int id, const char *text);
bool wifi_sock_take_closed(void);   /* true once after WIND 58 */
int wifi_app_on_line(const char *line);   /* app hook: return 1 if it used the line */
#endif
