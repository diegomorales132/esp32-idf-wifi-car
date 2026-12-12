% ESP-IDF Car Guide: Rebuild Your WiFi Car in VS Code
% Written for Diego, as the bridge from Arduino to the ESP32 drone firmware

# How to use this guide

You already have a working WiFi car. This guide rebuilds the **same car** with the **same wiring** but with a different toolchain: **ESP-IDF** (Espressif's own development framework) running inside **VS Code** with the **ESP-IDF extension**. Nothing on the car changes. Only the software does.

Why bother, if the Arduino version works?

1. **ESP-IDF is what the Arduino ESP32 core is built on.** Arduino is a friendly layer on top. Going to ESP-IDF removes the layer, so you see what `WiFi.begin()` and `digitalWrite()` really do.
2. **Your drone firmware is an ESP-IDF project.** Espressif's `esp-drone` is written for ESP-IDF. If you can build, flash and monitor an ESP-IDF project in VS Code, the drone stops being scary. See Part 8.
3. **It is a real-world skill.** Most professional ESP32 products ship on ESP-IDF.

The guide has six steps. Each one ends with something you can see working, so you always know which step broke.

| Step | What you build | What it proves |
|---|---|---|
| 1 | Install VS Code, the extension and ESP-IDF | The tools work |
| 2 | `hello_world` | You can build, flash and read the serial output |
| 3 | Blink, then the motor test | You can drive GPIO pins and the L298N |
| 4 | WiFi + web page + WebSocket | The phone can drive the car |
| 5 | PWM speed control (LEDC) | Variable speed on ENA and ENB |
| 6 | Troubleshooting and next steps | You can fix it when it breaks |

> **Honesty box: what was and was not tested.** The four example projects in `code/` were **compiled** with ESP-IDF **v6.1.1** for the `esp32` target (they build with no errors). I could **not** flash a real board or open a phone page, so **nothing here has run on your hardware yet**. The VS Code menu and command names come from Espressif's current documentation, but I could not click through the extension myself. If a name differs on your screen, use the Command Palette search (Ctrl+Shift+P) and type a few words of it. Part 9 lists exactly what is verified and what is not.

**The one idea that explains ESP-IDF:** an ESP-IDF program is a **project** made of **components**, built by **CMake**, configured by **Kconfig** (the menuconfig system), and run by **FreeRTOS** (a tiny operating system). You do not have to master any of these now. You only need to know where they show up:

```
 project/
 ├─ CMakeLists.txt        <- names the project (rarely edited)
 ├─ sdkconfig.defaults    <- your default settings (you edit this)
 ├─ main/
 │   ├─ CMakeLists.txt    <- which .c files and which components main needs
 │   ├─ Kconfig.projbuild <- your own menuconfig options (optional)
 │   └─ main.c            <- your code, starts at app_main()
 └─ build/                <- generated; never edit, safe to delete
```

# Part 0: Arduino to ESP-IDF cheat sheet

| Arduino | ESP-IDF | Why it differs |
|---|---|---|
| `setup()` and `loop()` | `app_main()` | Runs once as a FreeRTOS task. You write your own `while (1)` if you want a loop |
| `pinMode(p, OUTPUT)` | `gpio_config()` or `gpio_set_direction()` | One call can set many pins |
| `digitalWrite(p, v)` | `gpio_set_level(p, v)` | Same idea |
| `delay(500)` | `vTaskDelay(pdMS_TO_TICKS(500))` | Lets other tasks (like WiFi) run while you wait |
| `Serial.println()` | `ESP_LOGI(TAG, "...")` | Adds a level (I/W/E), a tag and a timestamp |
| `millis()` failsafe check in `loop()` | `esp_timer` one-shot timer | The timer calls you; no polling needed |
| `WiFi.begin()` | `esp_wifi_*` + event handlers | WiFi is event-driven: "got IP" is an event |
| `WebServer` + `WebSocketsServer` library | `esp_http_server` (built in, includes WebSockets) | No library install needed |
| `analogWrite()` / `ledcWrite()` | LEDC driver (`ledc_*`) | You set the timer and the channel yourself |
| Library Manager | Component Manager | Not needed for this car |

# Part 1: Install VS Code, the extension and ESP-IDF

## 1.1 What you are installing, and why three things

- **VS Code** is the editor.
- The **ESP-IDF extension** (made by Espressif) adds buttons and commands to VS Code: build, flash, monitor.
- **ESP-IDF itself** is the framework plus its toolchain: the compiler for the ESP32 chip, CMake, Ninja, Python tools and `esptool`. It is several GB.

The extension does not contain ESP-IDF. It finds an installation and drives it. That installation is made by **EIM**, the **ESP-IDF Installation Manager**, which the extension can launch for you.

> **Note on old tutorials.** Many videos show an old "ESP-IDF: Configure ESP-IDF extension" setup wizard. Espressif **removed that wizard in extension v2.0.2** and replaced it with EIM. If a tutorial tells you to click through that wizard, it is out of date. Follow the steps below.

## 1.2 Steps (Windows)

1. Install **Visual Studio Code** from code.visualstudio.com if you do not have it.
2. Open VS Code. Press **Ctrl+Shift+X** (Extensions), search **ESP-IDF**, and install the one published by **Espressif Systems**.
3. Open the Command Palette (**View > Command Palette**, or **Ctrl+Shift+P**) and run **ESP-IDF: Open ESP-IDF Installation Manager**. (Espressif's command list calls it "Open ESP-IDF Install Manager". Same command.)
4. In EIM, install ESP-IDF and its tools. Choose the **latest stable release**. At the time of writing that is **v6.1.1**, and it is the version I compiled the examples with. EIM downloads the compiler and the tools. This takes a while and a few GB, so do it on good WiFi.
5. When it finishes, EIM writes a file called `eim_idf.json` (on Windows by default `C:\Espressif\tools\eim_idf.json`). The extension finds it automatically. If you installed somewhere else, set the VS Code setting `idf.eimIdfJsonPath` to that file.
6. Run **ESP-IDF: Select Current ESP-IDF Version** from the Command Palette and pick the version you installed.
7. Check everything with **ESP-IDF: Doctor Command**. It prints a report of what it found. Read it. Every line should say a path or a version, not "not found".

**Why a version choice at all?** ESP-IDF changes between releases (v6.0 removed some old drivers, for example). A project is only guaranteed to build on the version it was written for. EIM can keep **several versions side by side**, and **Select Current ESP-IDF Version** switches between them. You will use this later when the drone firmware wants an older one.

## 1.3 Two precautions that save hours

- **Keep projects out of OneDrive and use a short path.** Your Desktop is synced by OneDrive. A build creates thousands of small files, and OneDrive syncing them can cause locked-file errors and very slow builds, and Windows has path-length limits. Create your projects in something like `C:\esp\` (for example `C:\esp\car\01_blink`). When a project works, **copy** it into your `Project Documentation` folder. This is a precaution I recommend, not something I could reproduce.
- **Your USB driver is already fine.** The same USB cable and COM port you used with the Arduino IDE work here. Close the Arduino IDE (and its Serial Monitor) first, because only one program can hold a COM port.

## 1.4 Checkpoint

**ESP-IDF: Doctor Command** runs without red errors. If it complains, see Part 7.

# Part 2: hello_world, the full build-flash-monitor loop

The goal of this step is to learn the three actions you will repeat for the rest of the guide:

```
  Build   ->   Flash   ->   Monitor
(compile)   (write to    (read the ESP32's
             the chip)    log output)
```

## 2.1 Create the project

1. Command Palette: **ESP-IDF: New Project**.
2. In the dropdown of detected setups, pick the ESP-IDF version you installed.
3. In the template list, pick the `hello_world` example if it is listed. If not, pick **sample_project** (a blank project) and paste the code from 2.2.
4. Click **Create Project Using Template ...**. Fill in the project name (`hello_world`), the location (`C:\esp\car`), the **IDF target** (`esp32`) and, if it asks, your serial port. Click **Create Project**, then **Open Project**.

Note that "esp32" is the **classic ESP32** chip. Your expansion board carries one. (Your drone uses an ESP32-S2. That is a different target. See Part 8.)

## 2.2 If you need the code, this is hello_world in spirit

```c
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void app_main(void)
{
    for (int i = 0; i < 10; i++) {
        printf("Hello from the ESP32, count %d\n", i);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
```

## 2.3 Target, port, build, flash, monitor

Open the Command Palette for each. The names below come from Espressif's command list:

| Do this | Command |
|---|---|
| Choose the chip | **ESP-IDF: Set Espressif Device Target**, pick `esp32` |
| Choose the COM port | **ESP-IDF: Select Port to Use** |
| Compile | **ESP-IDF: Build Your Project** |
| Write to the board | **ESP-IDF: Flash Your Project** (choose **UART**, the normal USB cable) |
| Read the output | **ESP-IDF: Monitor Device** |
| All three at once | **ESP-IDF: Build, Flash and Start a Monitor on Your Device** |

The bottom **status bar** also has small icons for these (a build icon, a flash icon and a flame icon for build + flash + monitor). Hover over each to confirm what it does.

**Why a target step?** The same source code can be built for many different chips (ESP32, ESP32-S2, ESP32-C3...). Each needs a different compiler setup and different drivers. Setting the target tells CMake which one. If you change the target later, the extension rebuilds from scratch.

**Why a flash method?** "UART" means "through the USB-to-serial chip on your board", which is what you used with Arduino. JTAG and DFU are other routes you do not need yet.

## 2.4 What you should see

The first build is slow (1 to 5 minutes), because it compiles ESP-IDF itself. Later builds only recompile what you changed. After flashing, the monitor shows a boot log (lots of lines, `ESP-IDF v6...`), then your "Hello from the ESP32" lines.

To leave the monitor, press **Ctrl+]**. (This is the standard ESP-IDF monitor exit key. I could not confirm it in the extension's own documentation page, so if it does nothing, close the terminal panel.)

## 2.5 If flashing says "Failed to connect"

Most boards enter flashing mode automatically. If yours does not, hold the **BOOT** button on the board, run Flash, and release BOOT when the progress text starts. Also unplug the L298N **5V to ESP32 5V** wire while USB is connected, exactly as in your WiFi car journey notes, so two supplies are never joined.

## 2.6 Checkpoint

You see your own text in the monitor. If you do, the whole toolchain is proven, and every later step is just "change the code, press the flame".

# Part 3: GPIO, then the L298N

## 3.1 Blink (the smallest hardware test)

Make a new project called `01_blink` the same way. Replace `main/main.c` with the file `code/01_blink/main/main.c`:

```c
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define LED_GPIO GPIO_NUM_2
static const char *TAG = "blink";

void app_main(void)
{
    gpio_reset_pin(LED_GPIO);
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);

    int on = 0;
    while (1) {
        on = !on;
        gpio_set_level(LED_GPIO, on);
        ESP_LOGI(TAG, "LED %s", on ? "ON" : "OFF");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
```

And in `main/CMakeLists.txt` tell the build that `main` uses the GPIO driver:

```cmake
idf_component_register(SRCS "main.c"
                       PRIV_REQUIRES esp_driver_gpio)
```

**Why `PRIV_REQUIRES`?** In ESP-IDF every feature is a component, and a component only gets access to the ones it lists. Forget this line and you get "driver/gpio.h: No such file". It is the most common beginner build error. In ESP-IDF v6 the old all-in-one `driver` component is split into small ones named `esp_driver_gpio`, `esp_driver_ledc` and so on.

**Why `gpio_reset_pin` first?** It puts the pin in a clean, known state, because some pins come out of reset doing something else (GPIO 2 is a "strapping" pin that the chip reads at boot).

Most ESP32 dev boards have the blue LED on **GPIO 2**. If yours does not blink, it may be on another pin or have no user LED. The motor test below does not depend on it.

Checkpoint: the LED blinks every half second and the monitor prints `LED ON` / `LED OFF` with timestamps.

## 3.2 Motor test (reproduce your best debugging trick)

In the WiFi car journey, a sketch that turned on one L298N input at a time found a wrong wire. This is that test in ESP-IDF (`code/02_motor_test`). It configures all six pins in **one call**:

```c
#define PIN_IN1 GPIO_NUM_19
#define PIN_IN2 GPIO_NUM_18
#define PIN_IN3 GPIO_NUM_17
#define PIN_IN4 GPIO_NUM_16
#define PIN_ENA GPIO_NUM_21
#define PIN_ENB GPIO_NUM_4

gpio_config_t io = {
    .pin_bit_mask = (1ULL << PIN_IN1) | (1ULL << PIN_IN2) | (1ULL << PIN_IN3) |
                    (1ULL << PIN_IN4) | (1ULL << PIN_ENA) | (1ULL << PIN_ENB),
    .mode = GPIO_MODE_OUTPUT,
};
ESP_ERROR_CHECK(gpio_config(&io));
```

`pin_bit_mask` is a number where **bit N means GPIO N**. `1ULL << 19` is "a one in the GPIO 19 position". The `|` operators combine several pins. `ESP_ERROR_CHECK` stops the program with a readable message if the call fails, which is how you catch mistakes early.

Then it sets ENA and ENB high (full speed), and turns each IN pin on for 3 seconds, logging which pin it is and what you should see.

**Put the car on a box so the wheels are in the air**, power the L298N from the battery, share the ground, and run it. Expected, from your journey notes:

| Log line | Expected wheels |
|---|---|
| IN1 | left side forward |
| IN2 | left side backward |
| IN3 | right side **backward** |
| IN4 | right side **forward** |

Right side backward on IN3 is *not* a bug. The right motors are wired opposite to the left, which is why the final code has `INVERT_B = true`.

**Why do this test again?** Because it separates problems. If this works, the wiring and the pins are right, and any later problem is in the WiFi or the page.

# Part 4: WiFi, a web page and WebSockets

Project: `code/03_wifi_car`. It does what your Arduino `esp32_wifi_car_ws.ino` does: join WiFi, serve a page with four buttons, receive button messages over a WebSocket, stop when you let go, and stop if the phone goes quiet for 600 ms.

## 4.1 The pieces, and why each exists

| Piece | ESP-IDF API | Arduino equivalent |
|---|---|---|
| Flash for settings | `nvs_flash_init()` | done for you |
| Network stack | `esp_netif_init()`, `esp_event_loop_create_default()`, `esp_netif_create_default_wifi_sta()` | done by `WiFi.mode()` |
| WiFi driver | `esp_wifi_init()`, `esp_wifi_set_config()`, `esp_wifi_start()` | `WiFi.begin()` |
| WiFi no-sleep | `esp_wifi_set_ps(WIFI_PS_NONE)` | `WiFi.setSleep(false)` |
| "Got an IP" | an **event handler** for `IP_EVENT_STA_GOT_IP` | `while (WiFi.status() != ...)` loop |
| Web server | `httpd_start()`, `httpd_register_uri_handler()` | `WebServer server(80)` |
| WebSocket | a URI handler with `.is_websocket = true`, then `httpd_ws_recv_frame()` | `WebSocketsServer ws(81)` |
| Failsafe | `esp_timer_create()` + `esp_timer_start_once()` | `millis()` compare in `loop()` |

**Events instead of a loop.** In Arduino you wait with `while (!connected) delay(500)`. In ESP-IDF, the WiFi driver tells *you* when something happens. The handler in the code reacts to three events: WiFi started (so call `esp_wifi_connect()`), disconnected (try again, so the car reconnects by itself) and got an IP (print the address). That is more robust than a loop, because the car recovers if the router restarts.

**One port, not two.** Your Arduino version used port 80 for the page and port 81 for the WebSocket. ESP-IDF's server handles both on port **80**: the page is at `/` and the WebSocket is at `/ws`. The page's JavaScript now connects to `'ws://' + location.host + '/ws'`.

## 4.2 Turn on WebSocket support (one line, easy to forget)

WebSocket support in the ESP-IDF HTTP server is **off by default**. The file `sdkconfig.defaults` turns it on:

```
CONFIG_HTTPD_WS_SUPPORT=y
```

Without it the code fails to compile ("`is_websocket` undeclared"). **Why a config file instead of code?** Because the feature changes how the server library is compiled, so it has to be decided before building. You can also set it in **ESP-IDF: SDK Configuration Editor** and search for "WebSocket". Using `sdkconfig.defaults` means the setting travels with the project and a fresh checkout works. Delete the generated `sdkconfig` after editing the defaults file, or the old value wins.

## 4.3 Put your WiFi name and password in, without hardcoding them in C

The project has `main/Kconfig.projbuild`, which adds a **WiFi Car** section to the configuration editor:

1. Run **ESP-IDF: SDK Configuration Editor**.
2. Search for **WiFi Car**.
3. Enter your **2.4 GHz** network name and password. (The ESP32 cannot join 5 GHz.)
4. Save.

These end up in the generated `sdkconfig`, not in your source file, so you will not accidentally put your password into a screenshot or a portfolio PDF. **Do not share your `sdkconfig` file.**

## 4.4 The motor logic is unchanged

```c
#define INVERT_A false
#define INVERT_B true

static void drive(int a, int b)   // a = left channel, b = right channel; -1, 0, 1
{
    if (INVERT_A) a = -a;
    if (INVERT_B) b = -b;
    gpio_set_level(PIN_IN1, a > 0);
    gpio_set_level(PIN_IN2, a < 0);
    gpio_set_level(PIN_IN3, b > 0);
    gpio_set_level(PIN_IN4, b < 0);
}
```

and the button mapping is the same as your Arduino code: `f` = `drive(1, 1)`, `b` = `drive(-1, -1)`, `l` = `drive(-1, 1)`, `r` = `drive(1, -1)`, anything else (including `s`) stops. The page has forward, left, right and backward only. Letting go sends `s`.

## 4.5 The failsafe, done with a timer

```c
esp_timer_stop(failsafe_timer);
esp_timer_start_once(failsafe_timer, 600 * 1000);   // microseconds
```

Every message restarts a 600 ms countdown. If no message arrives, the timer fires `failsafe_cb`, which stops the motors. The page re-sends the current command every 200 ms while a button is held, so a held button keeps the countdown from firing.

**Why this is better than the Arduino version:** nothing has to *check* the time. The failsafe works even if some other part of the program is busy.

## 4.6 Run it

1. Open `code/03_wifi_car` as a folder in VS Code (**File > Open Folder**), or create your own project and copy the files.
2. **Set Espressif Device Target** to `esp32` (needed once per project).
3. Enter WiFi details (4.3).
4. Build, flash and monitor with the flame button.
5. Watch the log. When WiFi connects it prints a line like:

   ```
   I (3201) car: Open this on your phone:  http://192.168.1.57/
   ```

6. Open that address on a phone on the **same 2.4 GHz WiFi**. Test with the wheels in the air first.

If the page loads but the car does not move, the monitor shows `WebSocket connected` when the page opens. If that line never appears, the page loaded but the WebSocket did not.

## 4.7 Differences you may notice from Arduino

- The IP can still change after a restart (same as before). Read it from the monitor each time, or give the car a fixed address in your router.
- The log is chattier. That is normal and useful. Lines starting `W` are warnings, `E` errors.
- `httpd_ws_recv_frame` is called with a buffer of 8 bytes. That is enough for one letter in step 4 and a letter plus a speed number in step 5. A longer message would be rejected, so keep messages short.

# Part 5: PWM speed control with LEDC

In the Arduino car, ENA and ENB were simply held HIGH: full speed or stopped. The L298N's **enable** pins accept PWM (a fast on/off signal). A 70 % on-time makes the motor behave like it has about 70 % power. That is **speed control**, and it was on your "possible next steps" list.

Project: `code/04_wifi_car_pwm`.

## 5.1 What LEDC is

LEDC stands for "LED Controller", because it was meant for dimming LEDs. It is the ESP32's hardware PWM generator, and it works perfectly for motors. Hardware PWM means the chip's circuitry produces the signal, so it does not use CPU time and does not wobble when WiFi is busy.

Two ideas:

- A **timer** decides the PWM **frequency** and how finely you can divide each cycle (**resolution**).
- A **channel** attaches a timer to one **pin** and holds that pin's **duty** (the on-time fraction).

Two L298N enable pins means **one timer, two channels**.

```c
ledc_timer_config_t t = {
    .speed_mode = LEDC_LOW_SPEED_MODE,
    .timer_num = LEDC_TIMER_0,
    .duty_resolution = LEDC_TIMER_10_BIT,   // duty runs 0..1023
    .freq_hz = 5000,
    .clk_cfg = LEDC_AUTO_CLK,
};
ESP_ERROR_CHECK(ledc_timer_config(&t));

ledc_channel_config_t c = {
    .gpio_num = PIN_ENA,                    // and again with PIN_ENB, channel 1
    .speed_mode = LEDC_LOW_SPEED_MODE,
    .channel = LEDC_CHANNEL_0,
    .timer_sel = LEDC_TIMER_0,
    .duty = 0,
    .hpoint = 0,
};
ESP_ERROR_CHECK(ledc_channel_config(&c));
```

Changing the speed:

```c
uint32_t duty = (1023 * speed_pct) / 100;
ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);   // nothing changes until this call
```

**Why 5 kHz?** Low frequencies (a few hundred Hz) make motors whine loudly and run rough. Much higher frequencies waste power in the L298N, which is an old driver that switches slowly. A few kHz is a sensible middle. If you hear whining, try 2 kHz or 10 kHz and compare.

**Why the pins are no longer set up with `gpio_config`:** LEDC takes over ENA and ENB, so the motor test's pin mask for them is removed in this project.

## 5.2 The speed slider

The page now has a slider and sends messages like `f70` (forward, 70 %). The ESP32 reads the letter for direction and the number for speed with `atoi`. The slider's minimum is **30 %**, because DC motors under load usually do not turn at all below some duty. That threshold is where the "dead zone" lives, and the right number depends on your battery and your motors.

The failsafe now also sets speed to 0.

## 5.3 Tune it

Run the car with the slider at 100 %, then lower it. Notice:

- **Where the motors stop turning** (your minimum). Set the slider's `min` to a bit above that.
- **Whether left and right match.** Two channels may need slightly different duties if the car curves on straights. Add a per-side trim only if you really see this.
- **Battery sag.** A weaker battery lowers top speed even at 100 %. That is real physics, not a bug.

## 5.4 Checkpoint

The car drives, the slider changes speed smoothly, and releasing the button still stops it.

# Part 6: Habits that make ESP-IDF easier

1. **Read the first error, not the last.** A build can print hundreds of lines. The real cause is the first line that says `error:`.
2. **Fix "No such file" by adding a component.** Look up which component provides the header and add it to `PRIV_REQUIRES`.
3. **Use `ESP_LOGI/W/E` with a tag per file.** The monitor lets you see which part spoke.
4. **Use `ESP_ERROR_CHECK` on setup calls.** If something is wrong, the program stops and tells you where, instead of failing quietly later.
5. **Commit or copy your project when it works,** before you change something big.
6. **Full clean when settings change strangely.** The command **ESP-IDF: Full Clean Project** deletes the build folder. Deleting `sdkconfig` regenerates it from `sdkconfig.defaults`.
7. **Do not edit files in `build/`.** They are regenerated.

# Part 7: Troubleshooting

| Symptom | Likely cause | Fix |
|---|---|---|
| Extension says no ESP-IDF found | The extension cannot see EIM's install | Run **ESP-IDF: Open ESP-IDF Installation Manager**, install, then **Select Current ESP-IDF Version**. Set `idf.eimIdfJsonPath` if you installed elsewhere |
| Doctor Command shows red lines | Missing Python, Git or tools | Re-run EIM and read the doctor report line by line |
| `driver/gpio.h: No such file` | Component not listed | Add `esp_driver_gpio` to `PRIV_REQUIRES` in `main/CMakeLists.txt` |
| `ledc.h: No such file` | Same | Add `esp_driver_ledc` |
| `is_websocket` or `httpd_ws_*` undeclared | WebSocket support off | Add `CONFIG_HTTPD_WS_SUPPORT=y` to `sdkconfig.defaults`, delete `sdkconfig`, rebuild |
| Build fails right after you changed target | Stale build files | **Full Clean Project**, set target again |
| "Failed to connect to ESP32" | Wrong port, port in use, or board not in boot mode | Close Arduino IDE and other monitors, re-select port, hold BOOT while flashing |
| Port does not appear | Bad cable (charge-only) or no driver | Try another data cable, check Device Manager |
| Boot loops with brownout messages | Not enough power on the 5V pin | Check the 5V wire from the L298N, shorten wires, charge the battery (see the WiFi car journey) |
| WiFi never connects | Wrong password, or a 5 GHz-only network | Re-enter it in **SDK Configuration Editor**, use the 2.4 GHz network |
| Page loads, car does not move | WebSocket not connecting | Look for `WebSocket connected` in the monitor |
| One side runs the wrong way | Motor wiring is opposite | Flip `INVERT_A` or `INVERT_B`, as before. Do not rewire |
| Car cannot turn | Both motors of a side must share an L298N block | A wiring fix, not code (journey problem 6) |
| Car keeps going after you stop | Failsafe not triggering | Check the `esp_timer` lines are present and `FAILSAFE_US` is 600000 |
| Latency feels slow | WiFi power save or a weak signal | Confirm `esp_wifi_set_ps(WIFI_PS_NONE)` is there, move closer to the router |

# Part 8: How this connects to your drone

The ESP-IDF skills you just practised are the same ones the drone needs.

| Skill from this guide | Where it appears in the drone |
|---|---|
| New project, set target, build, flash, monitor | Same loop. The drone uses **`esp32s2`**, not `esp32`, so you run **Set Espressif Device Target** and pick the S2 |
| `PRIV_REQUIRES` and components | The drone project is made of many components (stabilizer, sensors, motors) |
| `sdkconfig` / menuconfig | `esp-drone` is configured with menuconfig: you choose the **flight board type and the motor type**. Your board follows Espressif's ESP32-S2-Drone V1.2 pin map |
| LEDC PWM | Brushed drone motors are driven by LEDC PWM too. It is the same driver as in Part 5, just at higher frequency and fed by a flight controller instead of a slider |
| FreeRTOS tasks and timers | The flight controller runs as several real-time tasks (read the MPU6050, compute PID, set motor outputs, handle WiFi) |
| Events and the HTTP/WebSocket stack | `esp-drone` is controlled over WiFi from a phone app, using the same kind of WiFi plumbing |
| Logs with `ESP_LOGx` | Your main way to debug a drone safely on a bench |

**Version warning:** `esp-drone`'s documentation points to ESP-IDF **release/v4.4**, while my earlier notes for your drone mention v5.5. I did not confirm which one the current `esp-drone` code builds on. When you start the drone firmware, read the `esp-drone` README first and install the version it asks for. Because EIM keeps several versions side by side and **Select Current ESP-IDF Version** switches between them, the v6.1.1 you install for the car does not block this.

**Why you should do the car first:** a drone has no forgiving failure mode. Learning the tools on a car whose worst bug is that it drives into a wall is a much cheaper place to make mistakes. Also, your failsafe habit ("stop if the phone goes silent") is exactly what a drone needs, and for a drone it matters much more.

# Part 9: What is verified and what is not

**Verified (done in my build environment):**

- All four projects (`01_blink`, `02_motor_test`, `03_wifi_car`, `04_wifi_car_pwm`) **compile with no errors** for the `esp32` target with **ESP-IDF v6.1.1** using the real Espressif toolchain (the component names such as `esp_driver_gpio`, `esp_driver_ledc` and `esp_http_server`, and the API calls, are therefore real for that version).
- The WebSocket option name (`CONFIG_HTTPD_WS_SUPPORT`) appears in the generated configuration.
- The VS Code command names and the install flow are taken from Espressif's current extension documentation (command list, installation page, extension release notes up to v2.3.0). The EIM flow replaced the old setup wizard in v2.0.2.

**Not verified:**

- **Nothing has been flashed or run on your board.** I have no ESP32 hardware. WiFi joining, the page, the WebSocket from a phone, the motor directions, the failsafe and the PWM behaviour are written to match your working Arduino code and your wiring notes, but are untested.
- I did not click through the VS Code extension. Menu wording or the status-bar icons may differ slightly. Use the Command Palette.
- `hello_world` being listed directly in the New Project template list is not confirmed on the documentation page I could read. The fallback (blank `sample_project` plus the code in 2.2) always works.
- The monitor exit key `Ctrl+]` is the standard ESP-IDF monitor key, not confirmed in the extension docs.
- The PWM frequency (5 kHz) and the slider minimum (30 %) are reasonable starting values, not tuned to your motors.
- The Windows-specific advice about OneDrive and short paths is a precaution.
- The drone's required ESP-IDF version (Part 8) is unchecked.

**If something fails, copy the first error line from the build output** and it will usually name the cause.

# Appendix A: Command cheat sheet

All commands are in the Command Palette (Ctrl+Shift+P) and begin with **ESP-IDF:**.

| Task | Command |
|---|---|
| Install or manage ESP-IDF | Open ESP-IDF Installation Manager |
| Pick the active ESP-IDF version | Select Current ESP-IDF Version |
| Check the setup | Doctor Command |
| New project | New Project |
| Choose chip | Set Espressif Device Target |
| Choose COM port | Select Port to Use |
| Edit settings (menuconfig) | SDK Configuration Editor |
| Compile | Build Your Project |
| Flash | Flash Your Project |
| Monitor | Monitor Device |
| All three | Build, Flash and Start a Monitor on Your Device |
| Wipe the build | Full Clean Project |
| A terminal with the ESP-IDF tools ready | Open ESP-IDF Terminal |

# Appendix B: Wiring and logic reference (unchanged from the Arduino car)

| ESP32 GPIO | L298N | Notes |
|---|---|---|
| 19 | IN1 | left forward |
| 18 | IN2 | left backward |
| 17 | IN3 | right backward (hardware), so `INVERT_B = true` |
| 16 | IN4 | right forward (hardware) |
| 21 | ENA | PWM from step 5 |
| 4 | ENB | PWM from step 5 |

- L298N **5V** to ESP32 **5V**, and a **shared GND**. Unplug the 5V wire while USB is connected.
- Left motors on one motor block, right motors on the other.
- Page: forward, left, right, backward only. Letting go stops. The failsafe stops after about 600 ms of silence.

# Appendix C: Files in this folder

```
esp32-idf-car/
├─ ESP-IDF CAR GUIDE.md / .pdf     this guide
└─ code/
   ├─ 01_blink/          step 3.1
   ├─ 02_motor_test/     step 3.2
   ├─ 03_wifi_car/       step 4 (full speed)
   └─ 04_wifi_car_pwm/   step 5 (PWM + slider)
```

Each folder is a complete ESP-IDF project. Do not keep the `build/` or `sdkconfig` files if you copy one: they are regenerated.
