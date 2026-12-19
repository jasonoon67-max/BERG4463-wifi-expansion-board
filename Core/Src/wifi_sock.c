#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "wifi_sock.h"
#include <stdbool.h>

__weak int wifi_app_on_line(const char *s) { (void)s; return 0; }
enum { CAP_NONE, CAP_ID, CAP_DATA };

static volatile int cap = CAP_NONE;
static volatile int cap_id = -1;
static volatile int pend_id = -1;
static volatile int pend_len;
static volatile bool closed_flag;

/* Called by the AT layer for lines that are not OK/ERROR/WIND */
static int on_rsp(const char *s)
{
    while (*s == ' ') s++;                              /* module pads some lines */
    if (cap == CAP_ID && strncmp(s, "ID:", 3) == 0) {   /* SOCKON reply */
        cap_id = atoi(s + 3);
        return 1;
    }
    if (cap == CAP_DATA) {                              /* SOCKR payload */
        printf("[sock rx] %s\r\n", s);
        return 1;
    }
    return wifi_app_on_line(s);      /* lines typed into the module's web page */
}

void wifi_sock_init(void) { wifi_set_rsp_hook(on_rsp); }

wifi_status_t wifi_sock_open(const char *host, uint16_t port, int *id)
{
    char cmd[96];
    snprintf(cmd, sizeof cmd, "AT+S.SOCKON=%s,%u,t,ind", host, (unsigned)port);
    cap_id = -1; cap = CAP_ID;
    wifi_status_t s = wifi_cmd(cmd, 15000);
    cap = CAP_NONE;
    if (s != WIFI_OK) return s;
    if (cap_id < 0)   return WIFI_ERR_MODULE;
    *id = cap_id;
    return WIFI_OK;
}

wifi_status_t wifi_sock_send(int id, const char *data, uint16_t len)
{
    char cmd[40];
    wifi_status_t s;
    snprintf(cmd, sizeof cmd, "AT+S.SOCKW=%02d,%u", id, (unsigned)len);
    if ((s = wifi_send_cmd(cmd)))        return s;   /* command line + CR */
    if ((s = wifi_send_raw(data, len)))  return s;   /* then exactly len bytes */
    return wifi_wait_response(3000);
}

wifi_status_t wifi_sock_close(int id)
{
    char cmd[32];
    snprintf(cmd, sizeof cmd, "AT+S.SOCKC=%02d", id);
    return wifi_cmd(cmd, 3000);
}

/* Runs from the main loop: reads whatever WIND 55 announced */
void wifi_sock_service(void)
{
    if (pend_id < 0) return;
    int id = pend_id, n = pend_len;
    pend_id = -1;
    char cmd[32];
    cap = CAP_DATA;
    while (n > 0) {
        int chunk = (n > 100) ? 100 : n;
        snprintf(cmd, sizeof cmd, "AT+S.SOCKR=%02d,%d", id, chunk);
        if (wifi_cmd(cmd, 2000) != WIFI_OK) break;
        n -= chunk;
    }
    cap = CAP_NONE;
}

/* Called from the WIND hook: only sets flags, never sends AT commands */
void wifi_sock_on_wind(int id, const char *text)
{
    if (id == 55) {                          /* "Pending Data:<sock>:<bytes>" */
        const char *p = strchr(text, ':');
        int sk, n;
        if (p && sscanf(p + 1, "%d:%d", &sk, &n) == 2) {
            pend_len = n;
            pend_id = sk;
        }
    }
    if (id == 58) closed_flag = true;        /* "Socket Closed:<id>" */
}

bool wifi_sock_take_closed(void)
{
    bool r = closed_flag;
    closed_flag = false;
    return r;
}
