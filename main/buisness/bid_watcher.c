#include "bid_watcher.h"

#include "esp_check.h"
#include "esp_log.h"
#include "esp_sleep.h"

static const char *TAG = "BID-WATCHER";

static bool bid_watcher_buttons_released(const bid_watcher_ctx_t *ctx)
{
    return gpio_get_level(ctx->config.sell_btn_pin) != 0 &&
           gpio_get_level(ctx->config.buy_btn_pin) != 0;
}

static bool bid_watcher_rearm_if_released(bid_watcher_ctx_t *ctx)
{
    if (!bid_watcher_buttons_released(ctx)) {
        return false;
    }

    portENTER_CRITICAL(&ctx->state_lock);
    bool can_rearm = ctx->state.is_initialized &&
                     ctx->state.bid_triggered &&
                     ctx->state.server_response_received;
    if (can_rearm) {
        ctx->state.bid_triggered = false;
        ctx->state.server_response_received = false;
        ctx->state.is_bid_active = true;
    }
    portEXIT_CRITICAL(&ctx->state_lock);

    if (can_rearm) {
        gpio_intr_enable(ctx->config.sell_btn_pin);
        gpio_intr_enable(ctx->config.buy_btn_pin);
    }
    return can_rearm;
}

static void bid_watcher_release_timer_callback(TimerHandle_t timer)
{
    bid_watcher_ctx_t *ctx = (bid_watcher_ctx_t *)pvTimerGetTimerID(timer);
    if (bid_watcher_rearm_if_released(ctx)) {
        xTimerStop(timer, 0);
    }
}

static void bid_watcher_button_isr(void *arg)
{
    bid_watcher_isr_arg_t *isr_arg = (bid_watcher_isr_arg_t *)arg;
    bid_watcher_ctx_t *ctx = isr_arg->ctx;

    /*
     * Wake-up is level-triggered. Disable both inputs before recording the
     * first bid so a held button cannot continuously retrigger the ISR.
     */
    gpio_intr_disable(ctx->config.sell_btn_pin);
    gpio_intr_disable(ctx->config.buy_btn_pin);

    portENTER_CRITICAL_ISR(&ctx->state_lock);
    if (ctx->state.is_initialized && ctx->state.is_bid_active) {
        ctx->state.bid_info.type = isr_arg->type;
        ctx->state.bid_triggered = true;
        ctx->state.is_bid_active = false;
        ctx->state.server_response_received = false;
    }
    portEXIT_CRITICAL_ISR(&ctx->state_lock);
}

static esp_err_t bid_watcher_add_isr(
    gpio_num_t pin,
    bid_watcher_isr_arg_t *isr_arg)
{
    return gpio_isr_handler_add(pin, bid_watcher_button_isr, isr_arg);
}

esp_err_t bid_watcher_init(bid_watcher_ctx_t *ctx)
{
    ESP_RETURN_ON_FALSE(ctx != NULL, ESP_ERR_INVALID_ARG, TAG, "context is null");
    ESP_RETURN_ON_FALSE(
        ctx->config.sell_btn != NULL && ctx->config.buy_btn != NULL,
        ESP_ERR_INVALID_ARG,
        TAG,
        "button configuration is null");

    ESP_LOGI(TAG, "Initializing bid watcher");
    ESP_RETURN_ON_ERROR(
        gpio_config(ctx->config.sell_btn), TAG, "sell button GPIO config failed");
    ESP_RETURN_ON_ERROR(
        gpio_config(ctx->config.buy_btn), TAG, "buy button GPIO config failed");
    ESP_RETURN_ON_ERROR(
        gpio_wakeup_enable(ctx->config.sell_btn_pin, GPIO_INTR_LOW_LEVEL),
        TAG,
        "sell button wake-up config failed");
    ESP_RETURN_ON_ERROR(
        gpio_wakeup_enable(ctx->config.buy_btn_pin, GPIO_INTR_LOW_LEVEL),
        TAG,
        "buy button wake-up config failed");
    ESP_RETURN_ON_ERROR(
        esp_sleep_enable_gpio_wakeup(), TAG, "GPIO wake-up enable failed");

    ctx->release_timer = xTimerCreate(
        "bid_release",
        pdMS_TO_TICKS(20),
        pdTRUE,
        ctx,
        bid_watcher_release_timer_callback);
    ESP_RETURN_ON_FALSE(
        ctx->release_timer != NULL,
        ESP_ERR_NO_MEM,
        TAG,
        "release timer allocation failed");

    portENTER_CRITICAL(&ctx->state_lock);
    ctx->state.cycles_passed = 0;
    ctx->state.is_bid_active = true;
    ctx->state.bid_triggered = false;
    ctx->state.server_response_received = false;
    ctx->sell_isr_arg = (bid_watcher_isr_arg_t){
        .ctx = ctx,
        .type = BID_TYPE_SELL,
    };
    ctx->buy_isr_arg = (bid_watcher_isr_arg_t){
        .ctx = ctx,
        .type = BID_TYPE_BUY,
    };
    ctx->state.is_initialized = true;
    portEXIT_CRITICAL(&ctx->state_lock);

    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        xTimerDelete(ctx->release_timer, 0);
        ctx->release_timer = NULL;
        ctx->state.is_initialized = false;
        return err;
    }

    err = bid_watcher_add_isr(ctx->config.sell_btn_pin, &ctx->sell_isr_arg);
    if (err != ESP_OK) {
        xTimerDelete(ctx->release_timer, 0);
        ctx->release_timer = NULL;
        ctx->state.is_initialized = false;
        return err;
    }

    err = bid_watcher_add_isr(ctx->config.buy_btn_pin, &ctx->buy_isr_arg);
    if (err != ESP_OK) {
        gpio_isr_handler_remove(ctx->config.sell_btn_pin);
        xTimerDelete(ctx->release_timer, 0);
        ctx->release_timer = NULL;
        ctx->state.is_initialized = false;
        return err;
    }

    return ESP_OK;
}

void bid_watcher_deinit(bid_watcher_ctx_t *ctx)
{
    if (ctx == NULL || !ctx->state.is_initialized) {
        return;
    }

    ESP_LOGI(TAG, "Deinitializing bid watcher");
    gpio_intr_disable(ctx->config.sell_btn_pin);
    gpio_intr_disable(ctx->config.buy_btn_pin);
    gpio_isr_handler_remove(ctx->config.sell_btn_pin);
    gpio_isr_handler_remove(ctx->config.buy_btn_pin);
    gpio_wakeup_disable(ctx->config.sell_btn_pin);
    gpio_wakeup_disable(ctx->config.buy_btn_pin);
    if (ctx->release_timer != NULL) {
        xTimerDelete(ctx->release_timer, portMAX_DELAY);
        ctx->release_timer = NULL;
    }

    portENTER_CRITICAL(&ctx->state_lock);
    ctx->state.is_initialized = false;
    ctx->state.bid_triggered = false;
    ctx->state.is_bid_active = false;
    ctx->state.server_response_received = false;
    portEXIT_CRITICAL(&ctx->state_lock);
}

bool bid_watcher_get_pending_bid(bid_watcher_ctx_t *ctx, bid_info_t *bid)
{
    if (ctx == NULL || bid == NULL) {
        return false;
    }

    portENTER_CRITICAL(&ctx->state_lock);
    bool pending = ctx->state.is_initialized && ctx->state.bid_triggered;
    if (pending) {
        *bid = ctx->state.bid_info;
    }
    portEXIT_CRITICAL(&ctx->state_lock);
    return pending;
}

bool bid_watcher_is_locked(bid_watcher_ctx_t *ctx)
{
    if (ctx == NULL) {
        return false;
    }

    portENTER_CRITICAL(&ctx->state_lock);
    bool locked = ctx->state.is_initialized && !ctx->state.is_bid_active;
    portEXIT_CRITICAL(&ctx->state_lock);
    return locked;
}

bool bid_watcher_acknowledge_server_response(bid_watcher_ctx_t *ctx)
{
    if (ctx == NULL) {
        return false;
    }

    portENTER_CRITICAL(&ctx->state_lock);
    bool acknowledged = ctx->state.is_initialized && ctx->state.bid_triggered;
    if (acknowledged) {
        ctx->state.server_response_received = true;
    }
    portEXIT_CRITICAL(&ctx->state_lock);

    if (!acknowledged) {
        return false;
    }
    if (!bid_watcher_rearm_if_released(ctx)) {
        return xTimerStart(ctx->release_timer, 0) == pdPASS;
    }
    return true;
}

uint16_t bid_watcher_get_cycles_passed(bid_watcher_ctx_t *ctx)
{
    if (ctx == NULL) {
        return 0;
    }

    portENTER_CRITICAL(&ctx->state_lock);
    uint16_t cycles_passed = ctx->state.cycles_passed;
    portEXIT_CRITICAL(&ctx->state_lock);
    return cycles_passed;
}

bool bid_watcher_set_cycles_passed(bid_watcher_ctx_t *ctx, uint16_t cycles_passed)
{
    if (ctx == NULL) {
        return false;
    }

    portENTER_CRITICAL(&ctx->state_lock);
    ctx->state.cycles_passed = cycles_passed;
    portEXIT_CRITICAL(&ctx->state_lock);
    return true;
}

bool bid_watcher_reset_cycles_passed(bid_watcher_ctx_t *ctx)
{
    return bid_watcher_set_cycles_passed(ctx, 0);
}