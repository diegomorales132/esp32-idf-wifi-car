# ESP32 WiFi Car in ESP-IDF

My [ESP32 WiFi Car](https://github.com/diegomorales132/esp32-wifi-car), rebuilt with **ESP-IDF** (Espressif's own framework) in **VS Code** instead of the Arduino IDE. The wiring and the behaviour are the same. Only the software stack changes, from Arduino's friendly wrappers to the real drivers, FreeRTOS, Kconfig and the ESP-IDF HTTP server.

I'm doing this because the firmware for my next big project, an ESP32 drone, is an ESP-IDF project.

**Status:** all four projects compile with no errors for the `esp32` target on ESP-IDF v6.1.1. They have not yet been flashed to the car.

## Projects

The guide builds up in small steps, and each step ends with something you can see working.

| Folder | What it does | Main ESP-IDF pieces |
|---|---|---|
| [`code/01_blink`](code/01_blink) | Blinks an LED | GPIO driver, `vTaskDelay` |
| [`code/02_motor_test`](code/02_motor_test) | Turns on IN1 to IN4 one at a time (the test that found my wiring bug) | GPIO, `ESP_LOGI` |
| [`code/03_wifi_car`](code/03_wifi_car) | Full car: WiFi, web page, WebSocket control, failsafe | `esp_wifi`, event handlers, `esp_http_server` with WebSockets, `esp_timer` |
| [`code/04_wifi_car_pwm`](code/04_wifi_car_pwm) | Adds a speed slider | LEDC PWM on ENA and ENB |

## Hardware and wiring

Same car and wiring as the Arduino version: ESP32 dev board, L298N, four 6 V motors and a 2S 18650 pack.

| ESP32 GPIO | L298N | Notes |
|---|---|---|
| 19 | IN1 | Left forward |
| 18 | IN2 | Left backward |
| 17 | IN3 | Right side, wired reversed (`INVERT_B = true`) |
| 16 | IN4 | Right side |
| 21 | ENA | PWM in project 04 |
| 4 | ENB | PWM in project 04 |

L298N 5V goes to ESP32 5V, with a shared GND. Unplug the 5V wire while the board is on USB.

## How to build

1. Install VS Code and the **ESP-IDF** extension, then install ESP-IDF through the extension's installation manager.
2. Open one project folder from `code/` (for example `code/03_wifi_car`).
3. Command Palette (Ctrl+Shift+P): **ESP-IDF: Set Espressif Device Target**, then pick `esp32`.
4. **ESP-IDF: SDK Configuration Editor**: under *WiFi Car*, enter your 2.4 GHz network name and password. They default to `YOUR_WIFI_NAME` / `YOUR_WIFI_PASSWORD`.
5. **ESP-IDF: Build, Flash and Start a Monitor on Your Device**. Read the IP address from the monitor and open it on your phone.

WiFi credentials live in the generated `sdkconfig`, not in the C source. `sdkconfig` is in `.gitignore`, so a real password never gets committed. Only `sdkconfig.defaults` is tracked, and it just turns on WebSocket support (`CONFIG_HTTPD_WS_SUPPORT=y`).

The full step-by-step guide is in [`docs/GUIDE.md`](docs/GUIDE.md) ([PDF](docs/GUIDE.pdf)).

## Arduino vs ESP-IDF: what changed

| Task | Arduino | ESP-IDF |
|---|---|---|
| Join WiFi | `WiFi.begin()` and a wait loop | `esp_wifi_*` plus an event handler that reconnects by itself |
| No WiFi sleep | `WiFi.setSleep(false)` | `esp_wifi_set_ps(WIFI_PS_NONE)` |
| Web page + WebSocket | Two libraries on ports 80 and 81 | One `esp_http_server` on port 80, WebSocket at `/ws` |
| Failsafe | `millis()` check in `loop()` | One-shot `esp_timer` re-armed on every command |
| Speed control | `analogWrite` / `ledcWrite` | LEDC timer and channels |
| Settings | Constants in the sketch | Kconfig menu (`Kconfig.projbuild`) |

## Lessons so far

- Events beat polling loops. The car reconnects on its own if the router restarts.
- Components must be declared (`PRIV_REQUIRES`), which shows exactly what each program depends on.
- Kconfig keeps secrets and tunable settings out of the source code.

## Next steps

- Flash and test on the real car, then tune the PWM frequency and the minimum speed.
- Use the same workflow for the `esp32s2` target and Espressif's `esp-drone` firmware ([esp32-phone-drone](https://github.com/diegomorales132/esp32-phone-drone)).

## License

[MIT](LICENSE)
