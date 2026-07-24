#include "bid_watcher_config.h"

static gpio_config_t sell_btn_config = {
    .mode = GPIO_MODE_INPUT,
    .pin_bit_mask = 1ULL << SELL_BTN_PIN,
    .pull_up_en = GPIO_PULLUP_ENABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_LOW_LEVEL,
};

static gpio_config_t buy_btn_config = {
    .mode = GPIO_MODE_INPUT,
    .pin_bit_mask = 1ULL << BUY_BTN_PIN,
    .pull_up_en = GPIO_PULLUP_ENABLE,
    .pull_down_en = GPIO_PULLDOWN_DISABLE,
    .intr_type = GPIO_INTR_LOW_LEVEL,
};

bid_watcher_ctx_t g_bid_watcher_ctx = {
    .config = {
        .sell_btn = &sell_btn_config,
        .buy_btn = &buy_btn_config,
        .sell_btn_pin = SELL_BTN_PIN,
        .buy_btn_pin = BUY_BTN_PIN,
    },
    .state = {
        .cycles_passed = 0,
        .is_initialized = false,
    },
    .state_lock = portMUX_INITIALIZER_UNLOCKED,
};
