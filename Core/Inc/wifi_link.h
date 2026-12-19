#ifndef WIFI_LINK_H
#define WIFI_LINK_H
#include <stdbool.h>

void wifi_link_init(void);
void wifi_link_service(void);   /* call every main-loop pass */
bool wifi_link_ready(void);     /* joined AND socket open */
int  wifi_link_sock(void);
void wifi_link_fault(void);     /* caller saw a send error */
#endif
