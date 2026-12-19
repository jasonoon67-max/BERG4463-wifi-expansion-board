#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "main.h"
#include "wifi_app.h"
#include "wifi_at.h"
#include "wifi_join.h"
#include "wifi_sock.h"

static bool     led_on;
static bool     btn;
static bool     page_dirty = true;
static bool     was_up;
static uint32_t t_btn, t_page;

/* Called by the AT layer for the text typed into /output_demo.html */
int wifi_app_on_line(const char *s)
{
    while (*s == ' ') s++;
    if      (strcmp(s, "LED_ON")  == 0) led_on = true;
    else if (strcmp(s, "LED_OFF") == 0) led_on = false;
    else return 0;

    HAL_GPIO_WritePin(LD2_GPIO_Port, LD2_Pin, led_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
    page_dirty = true;
    printf("[app] LD2 %s\r\n", led_on ? "ON" : "OFF");
    return 1;
}

/* Write /button.html into the module's RAM file system (UM1695 2.28, 2.29) */
static wifi_status_t page_write(void)
{
    char body[256];
    int n = snprintf(body, sizeof body,
        "<html><head><meta http-equiv=\"refresh\" content=\"2\"></head><body>"
        "<h2>NUCLEO-F411RE</h2><p>Button B1: %s</p><p>LED LD2: %s</p>"
        "<p><a href=/output_demo.html>LED control</a></p></body></html>",
        btn ? "PRESSED" : "released", led_on ? "ON" : "OFF");

    wifi_status_t s = wifi_cmd("AT+S.FSC=/button.html,512,0", 2000);
    if (s) return s;

    char cmd[48];
    snprintf(cmd, sizeof cmd, "AT+S.FSA=/button.html,%d", n);
    if ((s = wifi_send_cmd(cmd)))                  return s;
    if ((s = wifi_send_raw(body, (uint16_t)n)))    return s;
    return wifi_wait_response(2000);
}

void wifi_app_service(void)
{
    bool up = wifi_is_up();
    if (up && !was_up) page_dirty = true;     /* (re)joined: RAM files may be gone */
    was_up = up;

    uint32_t now = HAL_GetTick();

    if (now - t_btn >= 50) {                  /* sample B1 every 50 ms (debounce) */
        t_btn = now;
        bool pressed = (HAL_GPIO_ReadPin(B1_GPIO_Port, B1_Pin) == GPIO_PIN_RESET);
        if (pressed != btn) {
            btn = pressed;
            page_dirty = true;
            printf("[app] B1 %s\r\n", btn ? "pressed" : "released");
        }
    }

    if (page_dirty && up && (now - t_page) >= 500) {
        t_page = now;
        page_dirty = false;
        wifi_status_t s = page_write();
        printf("[app] page update -> %d\r\n", s);
        if (s != WIFI_OK) page_dirty = true;  /* retry later */
    }
}
