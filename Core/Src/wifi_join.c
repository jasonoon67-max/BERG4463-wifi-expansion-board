#include <stdio.h>
#include <string.h>
#include "main.h"
#include "wifi_join.h"
#include "wifi_sock.h"

static volatile bool up, failed, reboot_seen;
static char ip[16];

/* Strong version of the weak hook in wifi_at.c: tracks link state */
void wifi_on_event(int id, const char *text)
{
    wifi_sock_on_wind(id, text);
    printf("[WIND %d] %s\r\n", id, text);
    switch (id) {
    case 1:  up = false; reboot_seen = true; break;   /* Poweron: module rebooted */
    case 24: {                                        /* "WiFi Up:<ip>" */
        const char *p = strchr(text, ':');
        if (p) { strncpy(ip, p + 1, sizeof ip - 1); ip[sizeof ip - 1] = 0; }
        up = true; failed = false;
        break; }
    case 20: failed = true; break;                    /* JOINFAILED */
    case 30: case 33: case 40: case 41:
        up = false; break;                            /* link lost */
    }
}

bool        wifi_is_up(void) { return up; }
const char *wifi_ip(void)    { return ip; }

bool wifi_take_reboot_flag(void)
{
    bool r = reboot_seen;
    reboot_seen = false;
    return r;
}

static wifi_status_t set(const char *fmt, const char *arg)
{
    char cmd[128];
    snprintf(cmd, sizeof cmd, fmt, arg);
    return wifi_cmd(cmd, 2000);
}

wifi_status_t wifi_join(const char *ssid, const char *pass, uint32_t timeout_ms)
{
    wifi_status_t s;
    if ((s = wifi_cmd("AT+S.SCFG=wifi_mode,1", 2000)))      return s;
    if ((s = wifi_cmd("AT+S.SCFG=wifi_priv_mode,2", 2000))) return s;
    if ((s = wifi_cmd("AT+S.SCFG=ip_use_dhcp,1", 2000)))    return s;
    if ((s = set("AT+S.SSIDTXT=%s", ssid)))                 return s;
    if ((s = set("AT+S.SCFG=wifi_wpa_psk_text,%s", pass)))  return s;
    if ((s = wifi_cmd("AT+S.SCFG=ip_use_httpd,1", 2000))) 	return s;
    if ((s = wifi_cmd("AT&W", 3000)))                       return s;
    up = false; failed = false; ip[0] = 0;

    uint32_t t0 = HAL_GetTick();
    s = wifi_reset(5000);
    /* After a reset the module is busy crunching the PSK and ignores AT,
       so a timeout from wifi_reset's AT probe is expected here. */
    if (s != WIFI_OK && s != WIFI_ERR_TIMEOUT) return s;

    while (!up && !failed && (HAL_GetTick() - t0) < timeout_ms)
        wifi_poll();
    printf("join wait: %lu ms\r\n", (unsigned long)(HAL_GetTick() - t0));
    reboot_seen = false;               /* the reboot above was ours, not a fault */
    return up ? WIFI_OK : (failed ? WIFI_ERR_MODULE : WIFI_ERR_TIMEOUT);
}
