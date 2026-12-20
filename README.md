# BERG 4463 Microcontroller Technology – Reviving a Legacy Wi-Fi Expansion Board

| Member | Matric no. |
|---|---|
| Oon Jason | B122410200 |
| Alex Lau Ked Hou | B122410175 |

A from-scratch UART + AT-command driver (STM32 HAL, STM32CubeIDE) that revives an
**X-NUCLEO-IDW01M1** (SPWF01SA module, firmware 160129-c5bf5ce) on a **NUCLEO-F411RE**.
No X-CUBE-WIFI1, Mbed or other complete Wi-Fi stack is used, and the module firmware was not updated.

**Board note:** the brief names the NUCLEO-F303RE as an example and permits any STM32 Nucleo board; this project uses the NUCLEO-F411RE.
Board-specific parts are limited to the CubeMX `.ioc`, the clock set-up and the pin/ADC definitions.

## Tier reached: 3

| Tier | Requirement | Result |
|---|---|---|
| 1 | GPIO reset, boot messages, AT answers, join the AP, get an IP | Working |
| 2 | TCP socket exchange (internal temperature sent, ACK read back) | Working |
| 3 | Automatic recovery + complete app (LED and button from a browser via the module's web server) | Working – see "Tier 3 testing" |

## Pin map

| Function | Pin | Detail |
|---|---|---|
| Wi-Fi UART TX | PA9 | USART1_TX, AF7 |
| Wi-Fi UART RX | PA10 | USART1_RX, AF7, DMA2 Stream 2 Channel 4, circular |
| Wi-Fi module reset | PC12 | GPIO output (WIFI_RST) |
| Debug UART TX / RX | PA2 / PA3 | USART2, AF7, ST-LINK virtual COM port, 115200 8N1 |
| User LED LD2 | PA5 | active high |
| User button B1 | PC13 | active low |
| Temperature sensor | ADC1 channel 18 | internal sensor, 480-cycle sampling, ADC clock 25 MHz |
| CTS / RTS | PA11 / PA12 | not used (hardware flow control disabled) |

- Wi-Fi USART1 runs at 115200 baud.
- Jumpers: JP2 open, JP3 and JP4 at 1-2.
- Clock: 100 MHz (HSE bypass from the ST-LINK 8 MHz MCO, PLL, APB1 /2, APB2 /1), board revision MB1136 C-04.
- The expansion board's own LEDs and SW2 are wired to the module's GPIOs, not to the STM32, so the web app
  uses the Nucleo's **LD2** and **B1**. The expansion board's blue LED2 is the module's own "running" indicator
  (UM1975), not driven by our code, so it does not follow `LED_ON` / `LED_OFF`.

## Source structure

| File | Role |
|---|---|
| `Core/Src/wifi_uart.c` | USART1 DMA circular receive with idle-line event (`HAL_UARTEx_ReceiveToIdle_DMA`), 1024-byte buffer, overflow and error counters |
| `Core/Src/wifi_at.c` | AT layer: `wifi_send_cmd`, `wifi_wait_response`, `wifi_cmd`, `wifi_reset`, all with timeouts; parses `+WIND` events |
| `Core/Src/wifi_join.c` | Sets the config, saves it (`AT&W`), resets and waits for `WIND 24` (WiFi Up + IP) |
| `Core/Src/wifi_sock.c` | TCP client: open, send (`SOCKW`), read (`SOCKR`), close |
| `Core/Src/wifi_link.c` | Supervisor: detects lost Wi-Fi or socket, re-opens the socket, full re-join after 45 s without Wi-Fi |
| `Core/Src/wifi_app.c` | LED and button web page (`/button.html`) |
| `Core/Src/temp_sensor.c` | Internal temperature, two-point factory calibration |
| `tools/listener.py` | PC-side TCP listener on port 5000, replies `ACK <data>` |

Design notes:
- Reception is interrupt/DMA driven into a circular buffer, never polled. Waiting loops keep calling `wifi_poll()`
  instead of `HAL_Delay`, so events and the buffer are still serviced.
- Event callbacks (for example WIND 55, 58, 1) only set flags. The AT commands run later from the main loop,
  because the callback runs inside `wifi_poll`, which `wifi_wait_response` also calls.
- After a reset with a saved password the module needs about 10-12 s (`WIND 46 Crunching PSK`) and does not answer `AT`,
  so `wifi_join` tolerates the probe timeout and waits for `WIND 24`.
- The supervisor in `wifi_link.c` is a small state machine (wait for link, open socket, running). It re-opens the
  socket as soon as Wi-Fi is back and forces a full re-join if there is no Wi-Fi for 45 s.

## Build and run

1. Open the project in STM32CubeIDE and build.
2. Copy `Core/Inc/wifi_secrets.h.example` to `Core/Inc/wifi_secrets.h` and fill in your SSID, password,
   the PC's IPv4 address (`SERVER_IP`) and `SERVER_PORT 5000`. `wifi_secrets.h` is git-ignored and is never committed.
3. On a PC on the same Wi-Fi run `python tools/listener.py`.
4. Flash the board and open the ST-LINK COM port at 115200 baud for the log.
5. Web app: `http://<module-ip>/button.html` shows B1 (pressed/released) and LD2 (ON/OFF);
   type `LED_ON` or `LED_OFF` in `http://<module-ip>/output_demo.html` to switch LD2.

The module is 2.4 GHz only, and `SERVER_IP` must be the PC's address on the same network the board joins.

## Evidence (serial log)

**Tier 1 – join (lab AP, module IP 192.168.0.50, join time 9–13 s over several runs):**
```
[WIND 1] Poweron (160129-c5bf5ce-SPWF01S)
[WIND 0] Console active
[WIND 46] WPA: Crunching PSK...
[WIND 19] WiFi Join:24:C0:13:D0:34:15
[WIND 25] WiFi Association with 'Minanugei' successful
[WIND 51] WPA Handshake Complete
[WIND 24] WiFi Up:192.168.0.50
join wait: 11650 ms
join -> 0, ip = 192.168.0.50
```

**Tier 2 – temperature sent every 3 s, ACK read back:**
```
[link] sock open -> 0, id = 0
send -> 0: temp=39.50 C
[WIND 55] Pending Data:0:17
[sock rx] ACK temp=39.50 C
```
The PC listener prints `rx: temp=39.50 C`. The internal sensor reads about 37–39.5 °C (die temperature).

**Tier 3 – socket loss recovery:**
```
[WIND 58] Socket Closed:0
[link] lost (wifi up = 1) -> waiting for Wi-Fi
[link] Wi-Fi is back, ip = 192.168.0.50
[link] sock open -> 0, id = 0
send -> 0: temp=38.85 C
[sock rx] ACK temp=38.85 C
```
The listener shows a new `connected` and the readings resume.

**Tier 3 – access point switched off and on (phone hotspot as AP, PC and board on the same hotspot), excerpt:**
```
[WIND 41] WiFi Disassociation:1
[WIND 40] WiFi Deauthentication:1
[link] lost (wifi up = 0) -> waiting for Wi-Fi
[WIND 21] WiFi Scanning
[WIND 35] WiFi Scan Complete (0x0)
[link] no Wi-Fi for 45000 ms -> full re-join
[WIND 1] Poweron (160129-c5bf5ce-SPWF01S)
[WIND 24] WiFi Up:10.89.170.77
join wait: 9171 ms
[link] re-join -> 0
[app] page update -> 0
[link] Wi-Fi is back, ip = 10.89.170.77
[link] sock open -> 0, id = 0
send -> 0: temp=39.50 C
[sock rx] ACK temp=39.50 C
```
The listener printed `closed: (...)` when the link died, then `connected: (...)` and `rx: temp=...` again after recovery.
No reset or re-flash was done by hand.

**Access-point-off runs (screen recordings, same behaviour each time):**

| Run | Hotspot off for | Full re-join `join wait` | Result |
|---|---|---|---|
| 1 | about 100 s | 59.8 s | socket reopened, readings resumed |
| 2 | about 90 s | 40.0 s | socket reopened, readings resumed |
| 3 | about 45 s | 9.2 s | socket reopened, readings resumed |

Screenshots are in the `docs/` folder:
- `docs/tier3_recovery_log.png` – serial log of the access-point-off recovery (loss, 45 s wait, re-join, socket reopened, readings resumed)
- `docs/tier3_button_pressed.png` – browser showing `button.html` with "Button B1: PRESSED" next to the serial log
- `docs/tier2_listener.png` – PC listener receiving the temperature readings

**Tier 3 – web app:** the log shows `[app] B1 pressed` / `released`, `[app] LD2 ON` / `OFF` and `[app] page update -> 0`
while the temperature socket keeps running. Typing `LED_ON` / `LED_OFF` into `/output_demo.html` was seen to switch
LD2 on the Nucleo board on and off.

## Tier 3 testing

- Socket loss: tested, recovers automatically (new connection on the listener).
- Access point switched off and on with the full app running: tested three times (about 45 s, 90 s and 100 s off).
  Each time the module reported the loss, the supervisor waited 45 s, re-joined, re-opened the socket and the
  readings resumed, with no manual reset.
- Web app (LED and button): tested through the log (`B1 pressed/released`, `LD2 ON/OFF`, `page update -> 0`) and
  by watching LD2 follow `LED_ON` / `LED_OFF`.
- Outages shorter than 45 s: not separately tested. By design the supervisor waits for the module to re-join by itself,
  and only forces a full re-join if there is still no Wi-Fi after 45 s.
- LED control across an outage: `LED_ON` switched the Nucleo's LD2 on. While the board was offline, `LED_OFF` had no
  effect (LD2 stayed on). After the board reconnected, LD2 turned off.
- After the board reconnected, LED control worked as before: `LED_ON` switched LD2 on and `LED_OFF` switched it off.
- `button.html` (viewed in a browser at the module's address) showed "Button B1: PRESSED" while B1 was held and
  "released" afterwards, with "LED LD2: ON" while LD2 was on, matching the log (`B1 pressed` / `released`,
  `page update -> 0`).

## Known limitations

- A TCP send returning status 0 only means the module buffered the bytes. Readings sent while the link is dead
  are lost (about 7 readings in one test) until the supervisor detects the loss.
- Loss detection depends on the module's events. In one run it only reported a socket close (`WIND 58`, `wifi up = 1`);
  in other runs it reported disassociation and deauthentication (`WIND 41` / `40`). The supervisor handles both, plus the
  45 s full re-join fallback, but detection can lag by several seconds.
- In the long-outage runs the module kept scanning but did not re-join before the 45 s fallback fired, so recovery
  from a long outage takes at least 45 s plus a join (about 10 s) once the AP is back.
- After a full re-join the supervisor prints `ERROR: Illegal Socket ID` once: it tries to close the old socket on a
  module that has just been reset. The message is harmless and the socket opens normally afterwards.
- Credentials are configured at build time in `wifi_secrets.h`.

## AI use declaration

AI (Claude, by Anthropic) was used as a tutor and coding assistant for: reading the datasheets and the SPWF01SA
manual (UM1695), planning the driver structure, drafting and debugging C and Python code, and drafting this README.
All AI-assisted code was built and tested on the hardware by the group, and every member can explain every line.
No complete Wi-Fi stack (X-CUBE-WIFI1, Mbed) was copied and the module firmware was not updated.
