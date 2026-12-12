// Step 1: blink the blue LED on the ESP32 board.
// Most 30/38-pin ESP32 DevKit boards have it on GPIO 2.
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define LED_GPIO GPIO_NUM_2
static const char *TAG = "blink";

void app_main(void)
{
    gpio_reset_pin(LED_GPIO);                        // put the pin in a known state
    gpio_set_direction(LED_GPIO, GPIO_MODE_OUTPUT);  // we drive it, we don't read it

    int on = 0;
    while (1) {
        on = !on;
        gpio_set_level(LED_GPIO, on);
        ESP_LOGI(TAG, "LED %s", on ? "ON" : "OFF");
        vTaskDelay(pdMS_TO_TICKS(500));              // wait 500 ms without blocking other tasks
    }
}
