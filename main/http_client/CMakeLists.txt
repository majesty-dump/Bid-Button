idf_component_register(
    SRCS "http.c"
    INCLUDE_DIRS "."
    REQUIRES
        freertos
        esp_event
        esp_wifi
        esp_system
        log
        nvs_flash
        lwip
        protocol_examples_common
        esp_http_client
)
