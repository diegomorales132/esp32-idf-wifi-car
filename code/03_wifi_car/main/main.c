// Step 3: WiFi car in ESP-IDF. HTTP page + WebSocket control, full speed (ENA/ENB held high).
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "driver/gpio.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

static const char *TAG = "car";

// ---- Pins (same as the Arduino car) ----
#define PIN_IN1 GPIO_NUM_19
#define PIN_IN2 GPIO_NUM_18
#define PIN_IN3 GPIO_NUM_17
#define PIN_IN4 GPIO_NUM_16
#define PIN_ENA GPIO_NUM_21
#define PIN_ENB GPIO_NUM_4

// a = channel A (left), b = channel B (right). -1 back, 0 stop, 1 forward.
#define INVERT_A false
#define INVERT_B true

#define FAILSAFE_US (600 * 1000)   // stop if no command for 600 ms

static esp_timer_handle_t failsafe_timer;

static void drive(int a, int b)
{
    if (INVERT_A) a = -a;
    if (INVERT_B) b = -b;
    gpio_set_level(PIN_IN1, a > 0);
    gpio_set_level(PIN_IN2, a < 0);
    gpio_set_level(PIN_IN3, b > 0);
    gpio_set_level(PIN_IN4, b < 0);
}

static void failsafe_cb(void *arg)
{
    drive(0, 0);
}

static void motors_init(void)
{
    gpio_config_t io = {
        .pin_bit_mask = (1ULL << PIN_IN1) | (1ULL << PIN_IN2) | (1ULL << PIN_IN3) |
                        (1ULL << PIN_IN4) | (1ULL << PIN_ENA) | (1ULL << PIN_ENB),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_config(&io));
    gpio_set_level(PIN_ENA, 1);
    gpio_set_level(PIN_ENB, 1);
    drive(0, 0);

    const esp_timer_create_args_t args = { .callback = failsafe_cb, .name = "failsafe" };
    ESP_ERROR_CHECK(esp_timer_create(&args, &failsafe_timer));
}

// ---- The web page (stored in flash, served as-is) ----
static const char PAGE[] =
"<!DOCTYPE html><html><head>"
"<meta name='viewport' content='width=device-width,initial-scale=1,user-scalable=no'>"
"<style>"
"html,body{margin:0;height:100%;overflow:hidden}"
"body{font-family:sans-serif;text-align:center;user-select:none;touch-action:none;display:flex;flex-direction:column;justify-content:center;align-items:center}"
".row{display:flex;justify-content:center}"
"button{width:28vmin;height:20vmin;font-size:8vmin;margin:1.5vmin;border-radius:4vmin}"
".gap{width:28vmin;margin:1.5vmin}"
"</style></head><body>"
"<div class='row'><button id='f'>&#9650;</button></div>"
"<div class='row'><button id='l'>&#9664;</button><div class='gap'></div><button id='r'>&#9654;</button></div>"
"<div class='row'><button id='b'>&#9660;</button></div>"
"<script>"
"let sock=null,timer=null,cur='s';"
"function connect(){sock=new WebSocket('ws://'+location.host+'/ws');sock.onclose=()=>setTimeout(connect,500);}"
"function send(c){if(sock&&sock.readyState===1)sock.send(c);}"
"function start(c){cur=c;send(c);clearInterval(timer);timer=setInterval(()=>send(cur),200);}"
"function stop(){clearInterval(timer);cur='s';send('s');}"
"for(const id of ['f','b','l','r']){const e=document.getElementById(id);"
"e.addEventListener('touchstart',ev=>{ev.preventDefault();start(id);});"
"e.addEventListener('touchend',ev=>{ev.preventDefault();stop();});"
"e.addEventListener('touchcancel',ev=>{ev.preventDefault();stop();});"
"e.addEventListener('mousedown',()=>start(id));e.addEventListener('mouseup',stop);}"
"connect();"
"</script></body></html>";

static esp_err_t page_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "text/html");
    return httpd_resp_send(req, PAGE, HTTPD_RESP_USE_STRLEN);
}

// Called for every WebSocket message AND once when the browser first connects (HTTP GET).
static esp_err_t ws_handler(httpd_req_t *req)
{
    if (req->method == HTTP_GET) {
        ESP_LOGI(TAG, "WebSocket connected");
        return ESP_OK;
    }
    uint8_t buf[8] = {0};
    httpd_ws_frame_t frame = { .payload = buf, .type = HTTPD_WS_TYPE_TEXT };
    esp_err_t err = httpd_ws_recv_frame(req, &frame, sizeof(buf) - 1);   // max 7 bytes
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "ws recv failed: %s", esp_err_to_name(err));
        drive(0, 0);
        return err;
    }
    if (frame.type == HTTPD_WS_TYPE_CLOSE) {
        drive(0, 0);
        return ESP_OK;
    }
    if (frame.type != HTTPD_WS_TYPE_TEXT || frame.len < 1) return ESP_OK;

    switch (buf[0]) {
    case 'f': drive(1, 1);   break;
    case 'b': drive(-1, -1); break;
    case 'l': drive(-1, 1);  break;
    case 'r': drive(1, -1);  break;
    default:  drive(0, 0);   break;
    }
    // Restart the dead-man timer: if no message arrives for 600 ms, failsafe_cb stops the car.
    esp_timer_stop(failsafe_timer);
    esp_timer_start_once(failsafe_timer, FAILSAFE_US);
    return ESP_OK;
}

static void start_webserver(void)
{
    httpd_config_t cfg = HTTPD_DEFAULT_CONFIG();
    httpd_handle_t server = NULL;
    ESP_ERROR_CHECK(httpd_start(&server, &cfg));

    static const httpd_uri_t page = { .uri = "/", .method = HTTP_GET, .handler = page_handler };
    static const httpd_uri_t ws = { .uri = "/ws", .method = HTTP_GET, .handler = ws_handler,
                                    .is_websocket = true };
    httpd_register_uri_handler(server, &page);
    httpd_register_uri_handler(server, &ws);
}

// ---- WiFi station ----
static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        ESP_LOGW(TAG, "WiFi lost, retrying");
        esp_wifi_connect();
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
        ESP_LOGI(TAG, "Open this on your phone:  http://" IPSTR "/", IP2STR(&e->ip_info.ip));
    }
}

static void wifi_init(void)
{
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL));

    wifi_config_t wc = { 0 };
    strlcpy((char *)wc.sta.ssid, CONFIG_CAR_WIFI_SSID, sizeof(wc.sta.ssid));
    strlcpy((char *)wc.sta.password, CONFIG_CAR_WIFI_PASSWORD, sizeof(wc.sta.password));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wc));
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));   // same as WiFi.setSleep(false): lower latency
    ESP_ERROR_CHECK(esp_wifi_start());
}

void app_main(void)
{
    esp_err_t r = nvs_flash_init();     // WiFi stores calibration data in NVS flash
    if (r == ESP_ERR_NVS_NO_FREE_PAGES || r == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        r = nvs_flash_init();
    }
    ESP_ERROR_CHECK(r);

    motors_init();
    wifi_init();
    start_webserver();
}
