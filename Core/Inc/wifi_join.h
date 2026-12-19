#ifndef WIFI_JOIN_H
#define WIFI_JOIN_H
#include <stdbool.h>
#include "wifi_at.h"

wifi_status_t wifi_join(const char *ssid, const char *pass, uint32_t timeout_ms);
bool          wifi_is_up(void);
const char   *wifi_ip(void);
bool wifi_take_reboot_flag(void);   /* true once after an unexpected module reboot */
#endif
