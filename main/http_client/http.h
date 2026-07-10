#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "protocol_examples_common.h"
#include "esp_http_client.h"

#include "lwip/err.h"
#include "lwip/sockets.h"
#include "lwip/sys.h"
#include "lwip/netdb.h"
#include "lwip/dns.h"
#include "sdkconfig.h"

#define BASE_URL_MAX_LENGTH (64)


// GET endpoints
#define PING_ENDPOINT "/ping"
#define TARGET_ASSET_PRICE_ENDPOINT "/price"


// POST endpoints
#define UPATE_ACTION_ENDPOINT "/update"


#define HTTP_WORKER_TASK_PRIORITY (4)



typedef struct {
    bool is_initialized;
    TaskHandle_t task_handle;
    esp_http_client_handle_t client;
} hyperborea_http_controller_state_t;

typedef struct {
    esp_http_client_config_t esp_http_client;
    uint16_t request_retries_count;
    char base_url[BASE_URL_MAX_LENGTH];
    char target_url[BASE_URL_MAX_LENGTH * 2];
} hyperborea_http_controller_config_t;

typedef struct {
    hyperborea_http_controller_config_t config;
    hyperborea_http_controller_state_t state;
} hyperborea_http_controller_context_t;

bool http_controller_init(hyperborea_http_controller_context_t *ctx);