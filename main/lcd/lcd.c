#include "lcd.h"

#include <string.h>
#include <stdlib.h>

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "jpeg_decoder.h"
#include "config/lcd_config.h"

static const char *TAG = "LCD";

#define LCD_COLOR_BLACK 0x0000

esp_err_t lcd_init(lcd_ctx_t *ctx)
{
    ESP_RETURN_ON_FALSE(ctx, ESP_ERR_INVALID_ARG, TAG, "ctx is null");
    ESP_RETURN_ON_FALSE(ctx->config.bus, ESP_ERR_INVALID_ARG, TAG, "bus config is null");
    ESP_RETURN_ON_FALSE(ctx->config.panel_io, ESP_ERR_INVALID_ARG, TAG, "panel io config is null");
    ESP_RETURN_ON_FALSE(ctx->config.panel_dev, ESP_ERR_INVALID_ARG, TAG, "panel dev config is null");
    ESP_RETURN_ON_FALSE(ctx->config.desc, ESP_ERR_INVALID_ARG, TAG, "lcd desc is null");

    ESP_LOGI(TAG, "LCD base configuration (SPI, backlight, IO)");
    ESP_RETURN_ON_ERROR(gpio_config(ctx->config.backlight), TAG, "backlight gpio config failed");
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_HOST, ctx->config.bus, SPI_DMA_CH_AUTO), TAG, "spi init failed");

    esp_lcd_panel_io_handle_t io_handle = NULL;
    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, ctx->config.panel_io, &io_handle),
        TAG, "panel io init failed");

    ESP_RETURN_ON_ERROR(
        esp_lcd_new_panel_st7789(io_handle, ctx->config.panel_dev, &ctx->state.panel),
        TAG, "st7789 init failed");

    ESP_RETURN_ON_ERROR(
        gpio_set_level(LCD_PIN_BK, !LCD_BK_LIGHT_ACTIVE_HIGH),
        TAG, "backlight off failed");

    ESP_LOGI(TAG, "Resetting panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(ctx->state.panel), TAG, "panel reset failed");

    ESP_LOGI(TAG, "Initializing panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(ctx->state.panel), TAG, "panel init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(ctx->state.panel, true), TAG, "panel on failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(LCD_PIN_BK, LCD_BK_LIGHT_ACTIVE_HIGH), TAG, "backlight on failed");

    const uint16_t h_res = ctx->config.desc->h_res;
    const uint16_t flush_lines = ctx->config.desc->flush_lines;
    ctx->state.line_buf = heap_caps_malloc(h_res * flush_lines * sizeof(uint16_t), MALLOC_CAP_DMA);
    ESP_RETURN_ON_FALSE(ctx->state.line_buf, ESP_ERR_NO_MEM, TAG, "line buffer alloc failed");

    ESP_LOGI(TAG, "LCD initialized (%dx%d)", h_res, ctx->config.desc->v_res);
    ctx->state.initialized = true;
    return ESP_OK;
}

void lcd_deinit(lcd_ctx_t *ctx)
{
    if (!ctx) {
        return;
    }

    if (ctx->state.line_buf) {
        heap_caps_free(ctx->state.line_buf);
        ctx->state.line_buf = NULL;
    }

    if (ctx->state.panel) {
        esp_lcd_panel_del(ctx->state.panel);
        ctx->state.panel = NULL;
    }

    ctx->state.initialized = false;
}

void lcd_clear(lcd_ctx_t *ctx)
{
    if (!ctx || !ctx->state.initialized) {
        ESP_LOGE(TAG, "LCD not initialized");
        return;
    }
    lcd_fill_color(ctx, LCD_COLOR_BLACK);
}

void lcd_fill_color(lcd_ctx_t *ctx, uint16_t color)
{
    if (!ctx || !ctx->state.initialized) {
        ESP_LOGE(TAG, "LCD not initialized");
        return;
    }

    const uint16_t lcd_h_size = ctx->config.desc->h_res;
    const uint16_t lcd_v_size = ctx->config.desc->v_res;
    const uint16_t flush_lines = ctx->config.desc->flush_lines;

    for (int i = 0; i < lcd_h_size * flush_lines; i++) {
        ctx->state.line_buf[i] = color;
    }

    for (int y = 0; y < lcd_v_size; y += flush_lines) {
        int h = flush_lines;
        if (y + h > lcd_v_size) {
            h = lcd_v_size - y;
        }
        esp_lcd_panel_draw_bitmap(ctx->state.panel, 0, y, lcd_h_size, y + h, ctx->state.line_buf);
    }
}

esp_err_t lcd_test_show_jpeg(lcd_ctx_t *ctx, const uint8_t *jpg_start, const uint8_t *jpg_end)
{
    if (!ctx || !ctx->state.initialized) {
        ESP_LOGE(TAG, "LCD not initialized");
        return ESP_ERR_INVALID_STATE;
    }

    const size_t jpg_size = jpg_end - jpg_start;
    const uint16_t lcd_h_size = ctx->config.desc->h_res;
    const uint16_t lcd_v_size = ctx->config.desc->v_res;
    const uint16_t flush_lines = ctx->config.desc->flush_lines;

    uint16_t *pixels = heap_caps_malloc(lcd_h_size * lcd_v_size * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!pixels) {
        pixels = heap_caps_malloc(lcd_h_size * lcd_v_size * sizeof(uint16_t), MALLOC_CAP_DMA);
    }
    ESP_RETURN_ON_FALSE(pixels, ESP_ERR_NO_MEM, TAG, "jpeg output buffer alloc failed");

    esp_jpeg_image_cfg_t jpeg_cfg = {
        .indata = (uint8_t *)jpg_start,
        .indata_size = jpg_size,
        .outbuf = (uint8_t *)pixels,
        .outbuf_size = lcd_h_size * lcd_v_size * sizeof(uint16_t),
        .out_format = JPEG_IMAGE_FORMAT_RGB565,
        .out_scale = JPEG_IMAGE_SCALE_0,
        .flags = {
            .swap_color_bytes = 1,
        },
    };

    esp_jpeg_image_output_t outimg = {0};
    esp_err_t err = esp_jpeg_decode(&jpeg_cfg, &outimg);
    if (err != ESP_OK) {
        free(pixels);
        ESP_RETURN_ON_ERROR(err, TAG, "jpeg decode failed");
    }

    lcd_fill_color(ctx, LCD_COLOR_BLACK);

    const int draw_w = (outimg.width > lcd_h_size) ? lcd_h_size : outimg.width;
    const int draw_h = (outimg.height > lcd_v_size) ? lcd_v_size : outimg.height;
    const int x_off = (lcd_h_size - draw_w) / 2;
    const int y_off = (lcd_v_size - draw_h) / 2;

    for (int y = 0; y < draw_h; y += flush_lines) {
        int h = flush_lines;
        if (y + h > draw_h) {
            h = draw_h - y;
        }
        for (int row = 0; row < h; row++) {
            memcpy(&ctx->state.line_buf[row * draw_w],
                   &pixels[(y + row) * outimg.width],
                   draw_w * sizeof(uint16_t));
        }
        esp_lcd_panel_draw_bitmap(ctx->state.panel, x_off, y_off + y, x_off + draw_w, y_off + y + h, ctx->state.line_buf);
    }

    free(pixels);
    ESP_LOGI(TAG, "JPEG displayed (%dx%d)", outimg.width, outimg.height);
    return ESP_OK;
}
