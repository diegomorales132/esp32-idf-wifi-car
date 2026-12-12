// Step 2: the one-pin-at-a-time motor test, in ESP-IDF.
// Turns on IN1, IN2, IN3, IN4 for 3 seconds each, with ENA/ENB held high.
// PUT THE CAR ON A BOX SO THE WHEELS ARE IN THE AIR.
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

#define PIN_IN1 GPIO_NUM_19
#define PIN_IN2 GPIO_NUM_18
#define PIN_IN3 GPIO_NUM_17
#define PIN_IN4 GPIO_NUM_16
#define PIN_ENA GPIO_NUM_21
#define PIN_ENB GPIO_NUM_4

static const char *TAG = "motor_test";

void app_main(void)
{
    // Configure all six pins as outputs in one call.
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << PIN_IN1) | (1ULL << PIN_IN2) | (1ULL << PIN_IN3) |
                        (1ULL << PIN_IN4) | (1ULL << PIN_ENA) | (1ULL << PIN_ENB),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&io));

    const gpio_num_t ins[4] = {PIN_IN1, PIN_IN2, PIN_IN3, PIN_IN4};
    const char *names[4] = {"IN1 (expect: left forward)", "IN2 (expect: left back)",
                            "IN3 (expect: right back)", "IN4 (expect: right forward)"};

    for (int i = 0; i < 4; i++) gpio_set_level(ins[i], 0);
    gpio_set_level(PIN_ENA, 1);   // full speed on both channels for this test
    gpio_set_level(PIN_ENB, 1);

    while (1) {
        for (int i = 0; i < 4; i++) {
            ESP_LOGI(TAG, "%s ON", names[i]);
            gpio_set_level(ins[i], 1);
            vTaskDelay(pdMS_TO_TICKS(3000));
            gpio_set_level(ins[i], 0);
            ESP_LOGI(TAG, "all off");
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
    }
}
