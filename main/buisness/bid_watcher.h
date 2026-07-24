#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/timers.h"

typedef enum {
    BID_TYPE_SELL,
    BID_TYPE_BUY,
} bid_type_t;

typedef struct {
    bid_type_t type;
} bid_info_t;

typedef struct {
    volatile bool is_initialized;
    uint16_t cycles_passed;
    volatile bool is_bid_active;
    volatile bool bid_triggered;
    volatile bool server_response_received;
    bid_info_t bid_info;
} bid_watcher_state_t;

typedef struct {
    const gpio_config_t *sell_btn;
    const gpio_config_t *buy_btn;
    gpio_num_t sell_btn_pin;
    gpio_num_t buy_btn_pin;
} bid_watcher_config_t;

typedef struct bid_watcher_ctx bid_watcher_ctx_t;

typedef struct {
    bid_watcher_ctx_t *ctx;
    bid_type_t type;
} bid_watcher_isr_arg_t;

struct bid_watcher_ctx {
    bid_watcher_config_t config;
    bid_watcher_state_t state;
    portMUX_TYPE state_lock;
    bid_watcher_isr_arg_t sell_isr_arg;
    bid_watcher_isr_arg_t buy_isr_arg;
    TimerHandle_t release_timer;
};

esp_err_t bid_watcher_init(bid_watcher_ctx_t *ctx);
void bid_watcher_deinit(bid_watcher_ctx_t *ctx);

bool bid_watcher_get_pending_bid(bid_watcher_ctx_t *ctx, bid_info_t *bid);
bool bid_watcher_is_locked(bid_watcher_ctx_t *ctx);
bool bid_watcher_acknowledge_server_response(bid_watcher_ctx_t *ctx);

uint16_t bid_watcher_get_cycles_passed(bid_watcher_ctx_t *ctx);
bool bid_watcher_set_cycles_passed(bid_watcher_ctx_t *ctx, uint16_t cycles_passed);
bool bid_watcher_reset_cycles_passed(bid_watcher_ctx_t *ctx);