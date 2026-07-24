#include "http.h"
#include "bid_watcher_config.h"


#define DEFAULT_BID_USERNAME "TABLE-17"

const char *TAG = "HTTP-TASK";

static char s_response_body[1024];
static int s_response_body_len = 0;

static esp_err_t _http_client_event_handler(esp_http_client_event_t *evt) {
    switch (evt->event_id) {
        case HTTP_EVENT_ON_DATA: {
            int remaining = (int)sizeof(s_response_body) - 1 - s_response_body_len;
            if (remaining > 0 && evt->data_len > 0) {
                int copy_len = evt->data_len < remaining ? evt->data_len : remaining;
                memcpy(&s_response_body[s_response_body_len], evt->data, copy_len);
                s_response_body_len += copy_len;
                s_response_body[s_response_body_len] = '\0';
            }
            break;
        }
        case HTTP_EVENT_ON_FINISH:
            s_response_body[s_response_body_len] = '\0';
            break;
        default:
            break;
    }
    return ESP_OK;
}

static bool _http_controller_is_initialized(hyperborea_http_controller_context_t *ctx) {
    return ctx != nullptr && ctx->state.is_initialized;
}


static bool _http_controller_init_esp_client(hyperborea_http_controller_context_t *ctx) {
    ctx->config.esp_http_client.event_handler = _http_client_event_handler;
    ctx->state.client = esp_http_client_init(&ctx->config.esp_http_client);
    return ctx->state.client != nullptr;
}

static void _http_controller_wait_ms(uint32_t delay_ms)
{
    /* Let PM/tickless idle enter light sleep automatically while task is blocked. */
    vTaskDelay(pdMS_TO_TICKS(delay_ms));
}

static void _http_controller_get_bitcoin_price(hyperborea_http_controller_context_t *ctx) {
    bid_info_t bid_info;
    bool bid_pending = bid_watcher_get_pending_bid(&g_bid_watcher_ctx, &bid_info);
    uint16_t cycles_passed =
        bid_watcher_get_cycles_passed(&g_bid_watcher_ctx);
    const char *bid_type = "none";
    if (bid_pending) {
        bid_type = bid_info.type == BID_TYPE_BUY ? "buy" : "sell";
    }

    int url_length = snprintf(
        ctx->config.target_url,
        sizeof(ctx->config.target_url),
        "%s%s?bid_type=%s&cycles_passed=%u",
        ctx->config.base_url,
        TARGET_ASSET_PRICE_ENDPOINT,
        bid_type,
        (unsigned int)cycles_passed);
    if (url_length < 0 || url_length >= (int)sizeof(ctx->config.target_url)) {
        ESP_LOGE(TAG, "Target URL is too long");
        return;
    }
    ESP_LOGI(TAG, "Target URL: %s", ctx->config.target_url);
    
    if (!_http_controller_init_esp_client(ctx)) {
        ESP_LOGE(TAG, "Failed to initialize HTTP client");
        return;
    }

    esp_http_client_handle_t client = ctx->state.client;
    ESP_LOGI(TAG, "Client: %p", client);

    esp_http_client_set_url(client, ctx->config.target_url);
    
    esp_http_client_set_method(client, HTTP_METHOD_GET);
    esp_http_client_set_header(client, "HeaderKey", "HeaderValue");
    esp_http_client_set_header(client, "Connection", "close");
    esp_http_client_set_username(client, DEFAULT_BID_USERNAME);

    s_response_body_len = 0;
    s_response_body[0] = '\0';
    esp_err_t err = esp_http_client_perform(client);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "HTTP perform failed: %s", esp_err_to_name(err));
        esp_http_client_cleanup(client);
        ctx->state.client = nullptr;
        
        bid_watcher_set_cycles_passed(
            &g_bid_watcher_ctx, cycles_passed + 1);
        return;
    }

    ESP_LOGI(TAG, "Resetting cycles passed");
    bid_watcher_reset_cycles_passed(&g_bid_watcher_ctx);
    int status_code = esp_http_client_get_status_code(client);
    int content_length = esp_http_client_get_content_length(client);
    ESP_LOGI(TAG, "HTTP status=%d content_length=%d", status_code, content_length);
    if (s_response_body_len > 0) {
        ESP_LOGI(TAG, "Response: %s", s_response_body);
    } else {
        ESP_LOGI(TAG, "Response body is empty");
    }
    esp_http_client_cleanup(client);
    ctx->state.client = nullptr;
    
}

static void _http_controller_task(void *pvParameter) {

    hyperborea_http_controller_context_t *ctx = (hyperborea_http_controller_context_t *)pvParameter;
    vTaskDelay(1000 / portTICK_PERIOD_MS);
    while(1) {

        ESP_LOGI(TAG, "Get Bitcoin price");

        _http_controller_get_bitcoin_price(ctx);

        _http_controller_wait_ms(1500);
    }
}


bool http_controller_init(hyperborea_http_controller_context_t *ctx) {
    bool result = false;


    if (!_http_controller_is_initialized(ctx)) {

        result = true;
        
        ESP_LOGI(TAG, "Create HTTP controller task");
        result &= xTaskCreate(_http_controller_task, "http_worker", 8192, ctx, HTTP_WORKER_TASK_PRIORITY, &ctx->state.task_handle) == pdTRUE;

        ctx->state.is_initialized = true;
    
    }

    return result;
}


