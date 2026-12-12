idf_component_register(SRCS "main.c"
                       PRIV_REQUIRES esp_driver_gpio esp_driver_ledc esp_wifi esp_netif esp_event
                                     esp_http_server nvs_flash esp_timer)
