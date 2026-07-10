#pragma once

#include "lcd/lcd.h"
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

#define LCD_HOST               SPI2_HOST
#define LCD_PIXEL_CLOCK_MHZ    20

#define LCD_SCLK_IO_NUM        6
#define LCD_MOSI_IO_NUM        7

// SKIP SPI QUAD MODE
#define LCD_MISO_IO_NUM        -1
#define LCD_QUADWP_IO_NUM      -1
#define LCD_QUADHD_IO_NUM      -1

#define LCD_PIN_DC             11
#define LCD_PIN_CS             10
#define LCD_PIN_RST            8

#define LCD_PIN_BK       4
#define LCD_BK_LIGHT_ACTIVE_HIGH 1

#define LCD_FLUSH_LINES        16
#define LCD_H_RES              240
#define LCD_V_RES              320
#define LCD_PIXEL_CLOCK_HZ     (LCD_PIXEL_CLOCK_MHZ * 1000 * 1000)


extern lcd_ctx_t g_lcd_ctx;
