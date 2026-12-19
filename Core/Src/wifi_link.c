#include <stdio.h>
#include "main.h"
#include "wifi_link.h"
#include "wifi_join.h"
#include "wifi_sock.h"
#include "wifi_secrets.h"

#define LINK_TIMEOUT_MS  45000u   /* wait this long for the module to rejoin itself */
#define SOCK_RETRY_MS     3000u

typedef enum { LS_WAIT_LINK, LS_OPEN_SOCK, LS_RUNNING } ls_t;

static ls_t     st = LS_WAIT_LINK;
static int      sock = -1;
static uint32_t t_mark;

void wifi_link_init(void)
{
    t_mark = HAL_GetTick() - SOCK_RETRY_MS;       /* first open attempt at once */
    st = wifi_is_up() ? LS_OPEN_SOCK : LS_WAIT_LINK;
}

bool wifi_link_ready(void) { return st == LS_RUNNING; }
int  wifi_link_sock(void)  { return sock; }

void wifi_link_fault(void)
{
    if (st == LS_RUNNING) {
        printf("[link] send failed -> recovering\r\n");
        st = LS_WAIT_LINK;
        t_mark = HAL_GetTick();
    }
}

void wifi_link_service(void)
{
    uint32_t now = HAL_GetTick();

    switch (st) {
    case LS_RUNNING:
        if (!wifi_is_up() || wifi_sock_take_closed() || wifi_take_reboot_flag()) {
            printf("[link] lost (wifi up = %d) -> waiting for Wi-Fi\r\n", wifi_is_up());
            st = LS_WAIT_LINK;
            t_mark = now;
        }
        break;

    case LS_WAIT_LINK:
        if (wifi_is_up()) {
            printf("[link] Wi-Fi is back, ip = %s\r\n", wifi_ip());
            st = LS_OPEN_SOCK;
            t_mark = now - SOCK_RETRY_MS;          /* try the socket at once */
        } else if (now - t_mark >= LINK_TIMEOUT_MS) {
            printf("[link] no Wi-Fi for %lu ms -> full re-join\r\n",
                   (unsigned long)(now - t_mark));
            wifi_status_t r = wifi_join(WIFI_SSID, WIFI_PASS, 60000);
            printf("[link] re-join -> %d\r\n", r);
            t_mark = HAL_GetTick();
        }
        break;

    case LS_OPEN_SOCK:
        if (!wifi_is_up()) { st = LS_WAIT_LINK; t_mark = now; break; }
        if (now - t_mark >= SOCK_RETRY_MS) {
            t_mark = now;
            if (sock >= 0) { wifi_sock_close(sock); sock = -1; }   /* best effort */
            wifi_status_t r = wifi_sock_open(SERVER_IP, SERVER_PORT, &sock);
            printf("[link] sock open -> %d, id = %d\r\n", r, sock);
            if (r == WIFI_OK) {
                wifi_sock_take_closed();           /* discard stale close events */
                st = LS_RUNNING;
            }
        }
        break;
    }
}
