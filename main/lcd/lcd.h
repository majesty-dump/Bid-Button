#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"

typedef struct {
    uint16_t h_res;
    uint16_t v_res;
    uint16_t flush_lines;
} lcd_desc_t;

typedef struct {
    
    spi_bus_config_t *bus;

    gpio_config_t *backlight;
    
    esp_lcd_panel_io_spi_config_t *panel_io;
    
    esp_lcd_panel_dev_config_t *panel_dev;

    lcd_desc_t *desc;

} lcd_config_t;

typedef struct {
    bool initialized;
    esp_lcd_panel_handle_t panel;
    uint16_t *line_buf;
} lcd_state_t;

typedef struct {
    lcd_config_t config;
    lcd_state_t state;
} lcd_ctx_t;


esp_err_t lcd_init(lcd_ctx_t *ctx);

void lcd_deinit(lcd_ctx_t *ctx);

void lcd_fill_color(lcd_ctx_t *ctx, uint16_t color);

esp_err_t lcd_test_show_jpeg(lcd_ctx_t *ctx, const uint8_t *jpg_start, const uint8_t *jpg_end);