#pragma once

#include <stddef.h>
#include <stdint.h>
#include <stdbool.h>

#include "esp_err.h"
#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"

typedef struct {
    const char *namespace_name;
} nvm_desc_t;

typedef struct {
    nvm_desc_t *desc;
} nvm_config_t;

typedef struct {
    bool initialized;
    nvs_handle_t handle;
} nvm_state_t;

typedef struct {
    nvm_config_t config;
    nvm_state_t state;
} nvm_ctx_t;

esp_err_t nvm_init(nvm_ctx_t *ctx);

void nvm_deinit(nvm_ctx_t *ctx);

esp_err_t nvm_set_blob(nvm_ctx_t *ctx, const char *key, const void *data, size_t len);

esp_err_t nvm_get_blob(nvm_ctx_t *ctx, const char *key, void *data, size_t *len);

esp_err_t nvm_set_str(nvm_ctx_t *ctx, const char *key, const char *value);

esp_err_t nvm_get_str(nvm_ctx_t *ctx, const char *key, char *buf, size_t *len);

esp_err_t nvm_erase_key(nvm_ctx_t *ctx, const char *key);

esp_err_t nvm_erase_all(nvm_ctx_t *ctx);

esp_err_t nvm_commit(nvm_ctx_t *ctx);
