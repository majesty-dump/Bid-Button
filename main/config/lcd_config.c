#include "lcd_config.h"

static const char *TAG = "LCD-CONFIG";

static spi_bus_config_t bus_config = {
    .sclk_io_num = LCD_SCLK_IO_NUM,
    .mosi_io_num = LCD_MOSI_IO_NUM,
    .miso_io_num = LCD_MISO_IO_NUM,
    .quadwp_io_num = LCD_QUADWP_IO_NUM,
    .quadhd_io_num = LCD_QUADHD_IO_NUM,
    .max_transfer_sz = LCD_FLUSH_LINES * LCD_H_RES * sizeof(uint16_t) + 8,
};

static gpio_config_t backlight_config = {
    .mode = GPIO_MODE_OUTPUT,
    .pin_bit_mask = 1ULL << LCD_PIN_BK,
};

static esp_lcd_panel_io_spi_config_t panel_io_config = {
    .dc_gpio_num = LCD_PIN_DC,
    .cs_gpio_num = LCD_PIN_CS,
    .pclk_hz = LCD_PIXEL_CLOCK_HZ,
    .lcd_cmd_bits = 8,
    .lcd_param_bits = 8,
    .spi_mode = 0,
    .trans_queue_depth = 10,
};

static esp_lcd_panel_dev_config_t panel_dev_config = {
    .reset_gpio_num = LCD_PIN_RST,
    .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
    .bits_per_pixel = 16,
};

static lcd_desc_t lcd_desc = {
    .h_res = LCD_H_RES,
    .v_res = LCD_V_RES,
    .flush_lines = LCD_FLUSH_LINES,
};

lcd_ctx_t g_lcd_ctx = {
    .config = {
        .bus = &bus_config,
        .backlight = &backlight_config,
        .panel_io = &panel_io_config,
        .panel_dev = &panel_dev_config,
        .desc = &lcd_desc,
    },
    .state = {
        .initialized = false,
        .panel = NULL,
        .line_buf = NULL,
    },
};
