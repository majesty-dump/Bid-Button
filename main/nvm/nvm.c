#include "nvm.h"

#include <string.h>

#include "esp_check.h"
#include "config/nvm_config.h"

static const char *TAG = "NVM";

esp_err_t nvm_init(nvm_ctx_t *ctx)
{
    ESP_RETURN_ON_FALSE(ctx, ESP_ERR_INVALID_ARG, TAG, "ctx is null");
    ESP_RETURN_ON_FALSE(ctx->config.desc, ESP_ERR_INVALID_ARG, TAG, "desc is null");
    ESP_RETURN_ON_FALSE(ctx->config.desc->namespace_name, ESP_ERR_INVALID_ARG, TAG, "namespace is null");

    if (ctx->state.initialized) {
        ESP_LOGW(TAG, "already initialized");
        return ESP_OK;
    }

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS partition truncated, erasing");
        ESP_RETURN_ON_ERROR(nvs_flash_erase(), TAG, "nvs flash erase failed");
        err = nvs_flash_init();
    }
    ESP_RETURN_ON_ERROR(err, TAG, "nvs flash init failed");

    ESP_RETURN_ON_ERROR(
        nvs_open(ctx->config.desc->namespace_name, NVS_READWRITE, &ctx->state.handle),
        TAG, "nvs open failed");

    ctx->state.initialized = true;
    ESP_LOGI(TAG, "initialized (ns=%s)", ctx->config.desc->namespace_name);
    return ESP_OK;
}

void nvm_deinit(nvm_ctx_t *ctx)
{
    if (!ctx || !ctx->state.initialized) {
        return;
    }

    nvs_close(ctx->state.handle);
    ctx->state.handle = 0;
    ctx->state.initialized = false;
    ESP_LOGI(TAG, "deinitialized");
}

esp_err_t nvm_set_blob(nvm_ctx_t *ctx, const char *key, const void *data, size_t len)
{
    ESP_RETURN_ON_FALSE(ctx && ctx->state.initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");
    ESP_RETURN_ON_FALSE(key && key[0], ESP_ERR_INVALID_ARG, TAG, "key is null/empty");
    ESP_RETURN_ON_FALSE(data || len == 0, ESP_ERR_INVALID_ARG, TAG, "data is null");
    ESP_RETURN_ON_FALSE(len <= NVM_MAX_VALUE_LEN, ESP_ERR_INVALID_SIZE, TAG, "value too large");

    ESP_RETURN_ON_ERROR(nvs_set_blob(ctx->state.handle, key, data, len), TAG, "set blob failed");
    ESP_RETURN_ON_ERROR(nvs_commit(ctx->state.handle), TAG, "commit failed");
    ESP_LOGI(TAG, "blob stored key=%s len=%u", key, (unsigned)len);
    return ESP_OK;
}

esp_err_t nvm_get_blob(nvm_ctx_t *ctx, const char *key, void *data, size_t *len)
{
    ESP_RETURN_ON_FALSE(ctx && ctx->state.initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");
    ESP_RETURN_ON_FALSE(key && key[0], ESP_ERR_INVALID_ARG, TAG, "key is null/empty");
    ESP_RETURN_ON_FALSE(len, ESP_ERR_INVALID_ARG, TAG, "len is null");

    esp_err_t err = nvs_get_blob(ctx->state.handle, key, data, len);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "blob not found key=%s", key);
        return err;
    }
    ESP_RETURN_ON_ERROR(err, TAG, "get blob failed");
    return ESP_OK;
}

esp_err_t nvm_set_str(nvm_ctx_t *ctx, const char *key, const char *value)
{
    ESP_RETURN_ON_FALSE(ctx && ctx->state.initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");
    ESP_RETURN_ON_FALSE(key && key[0], ESP_ERR_INVALID_ARG, TAG, "key is null/empty");
    ESP_RETURN_ON_FALSE(value, ESP_ERR_INVALID_ARG, TAG, "value is null");
    ESP_RETURN_ON_FALSE(strlen(value) < NVM_MAX_VALUE_LEN, ESP_ERR_INVALID_SIZE, TAG, "string too large");

    ESP_RETURN_ON_ERROR(nvs_set_str(ctx->state.handle, key, value), TAG, "set str failed");
    ESP_RETURN_ON_ERROR(nvs_commit(ctx->state.handle), TAG, "commit failed");
    ESP_LOGI(TAG, "str stored key=%s", key);
    return ESP_OK;
}

esp_err_t nvm_get_str(nvm_ctx_t *ctx, const char *key, char *buf, size_t *len)
{
    ESP_RETURN_ON_FALSE(ctx && ctx->state.initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");
    ESP_RETURN_ON_FALSE(key && key[0], ESP_ERR_INVALID_ARG, TAG, "key is null/empty");
    ESP_RETURN_ON_FALSE(len, ESP_ERR_INVALID_ARG, TAG, "len is null");

    esp_err_t err = nvs_get_str(ctx->state.handle, key, buf, len);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "str not found key=%s", key);
        return err;
    }
    ESP_RETURN_ON_ERROR(err, TAG, "get str failed");
    return ESP_OK;
}

esp_err_t nvm_erase_key(nvm_ctx_t *ctx, const char *key)
{
    ESP_RETURN_ON_FALSE(ctx && ctx->state.initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");
    ESP_RETURN_ON_FALSE(key && key[0], ESP_ERR_INVALID_ARG, TAG, "key is null/empty");

    esp_err_t err = nvs_erase_key(ctx->state.handle, key);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGW(TAG, "erase: key not found %s", key);
        return err;
    }
    ESP_RETURN_ON_ERROR(err, TAG, "erase key failed");
    ESP_RETURN_ON_ERROR(nvs_commit(ctx->state.handle), TAG, "commit failed");
    ESP_LOGI(TAG, "erased key=%s", key);
    return ESP_OK;
}

esp_err_t nvm_erase_all(nvm_ctx_t *ctx)
{
    ESP_RETURN_ON_FALSE(ctx && ctx->state.initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");

    ESP_RETURN_ON_ERROR(nvs_erase_all(ctx->state.handle), TAG, "erase all failed");
    ESP_RETURN_ON_ERROR(nvs_commit(ctx->state.handle), TAG, "commit failed");
    ESP_LOGI(TAG, "namespace erased");
    return ESP_OK;
}

esp_err_t nvm_commit(nvm_ctx_t *ctx)
{
    ESP_RETURN_ON_FALSE(ctx && ctx->state.initialized, ESP_ERR_INVALID_STATE, TAG, "not initialized");
    ESP_RETURN_ON_ERROR(nvs_commit(ctx->state.handle), TAG, "commit failed");
    return ESP_OK;
}
