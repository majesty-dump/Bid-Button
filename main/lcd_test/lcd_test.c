#include "lcd_test.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_vendor.h"
#include "jpeg_decoder.h"
#include "lcd_font.h"

static const char *TAG = "lcd_test";
// #define CONFIG_LCD_TEST_MODE_COLOR_BARS 1
#define CONFIG_LCD_TEST_MODE_JPEG 1


#define LCD_HOST               SPI2_HOST
#define LCD_FLUSH_LINES        16
#define LCD_COLOR_BLACK        0x0000
#define LCD_COLOR_WHITE        0xFFFF
#define LCD_COLOR_RED          0xF800
#define LCD_COLOR_GREEN        0x07E0
#define LCD_COLOR_BLUE         0x001F
#define LCD_COLOR_YELLOW       0xFFE0
#define LCD_COLOR_CYAN         0x07FF
#define LCD_COLOR_MAGENTA      0xF81F

#define LCD_H_RES              CONFIG_LCD_TEST_H_RES
#define LCD_V_RES              CONFIG_LCD_TEST_V_RES
#define LCD_PIXEL_CLOCK_HZ     (CONFIG_LCD_TEST_PIXEL_CLOCK_MHZ * 1000 * 1000)

typedef struct {
    esp_lcd_panel_handle_t panel;
    uint16_t *line_buf;
} lcd_test_ctx_t;

#if CONFIG_LCD_TEST_MODE_JPEG
extern const uint8_t test_image_jpg_start[] asm("_binary_test_image_jpg_start");
extern const uint8_t test_image_jpg_end[] asm("_binary_test_image_jpg_end");
#endif

static esp_err_t lcd_test_panel_init(lcd_test_ctx_t *ctx)
{
    gpio_config_t bk_gpio_config = {
        .mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = 1ULL << CONFIG_LCD_TEST_PIN_BK_LIGHT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&bk_gpio_config), TAG, "backlight gpio config failed");

    spi_bus_config_t buscfg = {
        .sclk_io_num = CONFIG_LCD_TEST_PIN_SCLK,
        .mosi_io_num = CONFIG_LCD_TEST_PIN_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_FLUSH_LINES * LCD_H_RES * sizeof(uint16_t) + 8,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(LCD_HOST, &buscfg, SPI_DMA_CH_AUTO), TAG, "spi init failed");

    esp_lcd_panel_io_handle_t io_handle = NULL;
    esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = CONFIG_LCD_TEST_PIN_DC,
        .cs_gpio_num = CONFIG_LCD_TEST_PIN_CS,
        .pclk_hz = LCD_PIXEL_CLOCK_HZ,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 10,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)LCD_HOST, &io_config, &io_handle),
                        TAG, "panel io init failed");

    esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = CONFIG_LCD_TEST_PIN_RST,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_RGB,
        .bits_per_pixel = 16,
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_st7789(io_handle, &panel_config, &ctx->panel),
                        TAG, "st7789 init failed");

    ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_LCD_TEST_PIN_BK_LIGHT, !CONFIG_LCD_TEST_BK_LIGHT_ACTIVE_HIGH),
                        TAG, "backlight off failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(ctx->panel), TAG, "panel reset failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(ctx->panel), TAG, "panel init failed");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_disp_on_off(ctx->panel, true), TAG, "panel on failed");

#if CONFIG_LCD_TEST_INVERT_COLOR
    ESP_RETURN_ON_ERROR(esp_lcd_panel_invert_color(ctx->panel, true), TAG, "invert failed");
#endif
#if CONFIG_LCD_TEST_SWAP_XY
    ESP_RETURN_ON_ERROR(esp_lcd_panel_swap_xy(ctx->panel, true), TAG, "swap xy failed");
#endif
#if CONFIG_LCD_TEST_MIRROR_X || CONFIG_LCD_TEST_MIRROR_Y
    ESP_RETURN_ON_ERROR(esp_lcd_panel_mirror(ctx->panel, CONFIG_LCD_TEST_MIRROR_X, CONFIG_LCD_TEST_MIRROR_Y),
                        TAG, "mirror failed");
#endif

    ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_LCD_TEST_PIN_BK_LIGHT, CONFIG_LCD_TEST_BK_LIGHT_ACTIVE_HIGH),
                        TAG, "backlight on failed");

    ctx->line_buf = heap_caps_malloc(LCD_H_RES * LCD_FLUSH_LINES * sizeof(uint16_t), MALLOC_CAP_DMA);
    ESP_RETURN_ON_FALSE(ctx->line_buf, ESP_ERR_NO_MEM, TAG, "line buffer alloc failed");

    ESP_LOGI(TAG, "ST7789 initialized (%dx%d)", LCD_H_RES, LCD_V_RES);
    return ESP_OK;
}

static void lcd_test_fill_color(lcd_test_ctx_t *ctx, uint16_t color)
{
    for (int i = 0; i < LCD_H_RES * LCD_FLUSH_LINES; i++) {
        ctx->line_buf[i] = color;
    }
    for (int y = 0; y < LCD_V_RES; y += LCD_FLUSH_LINES) {
        int h = LCD_FLUSH_LINES;
        if (y + h > LCD_V_RES) {
            h = LCD_V_RES - y;
        }
        esp_lcd_panel_draw_bitmap(ctx->panel, 0, y, LCD_H_RES, y + h, ctx->line_buf);
    }
}

static void lcd_test_show_color_bars(lcd_test_ctx_t *ctx)
{
    const uint16_t colors[] = {
        LCD_COLOR_RED, LCD_COLOR_GREEN, LCD_COLOR_BLUE,
        LCD_COLOR_YELLOW, LCD_COLOR_CYAN, LCD_COLOR_MAGENTA, LCD_COLOR_WHITE,
    };
    const int bar_count = sizeof(colors) / sizeof(colors[0]);
    const int bar_height = LCD_V_RES / bar_count;

    for (int bar = 0; bar < bar_count; bar++) {
        for (int i = 0; i < LCD_H_RES * LCD_FLUSH_LINES; i++) {
            ctx->line_buf[i] = colors[bar];
        }
        int y_start = bar * bar_height;
        int y_end = (bar == bar_count - 1) ? LCD_V_RES : y_start + bar_height;
        for (int y = y_start; y < y_end; y += LCD_FLUSH_LINES) {
            int h = LCD_FLUSH_LINES;
            if (y + h > y_end) {
                h = y_end - y;
            }
            esp_lcd_panel_draw_bitmap(ctx->panel, 0, y, LCD_H_RES, y + h, ctx->line_buf);
        }
    }
    ESP_LOGI(TAG, "Color bars displayed");
}

static void lcd_test_draw_char(lcd_test_ctx_t *ctx, int x, int y, char c, uint16_t fg, uint16_t bg, int scale)
{
    if (c < 32 || c > 127) {
        c = '?';
    }
    const uint8_t *glyph = lcd_font8x8[c - 32];
    const int char_w = 8 * scale;
    const int char_h = 8 * scale;

    uint16_t *buf = heap_caps_malloc(char_w * char_h * sizeof(uint16_t), MALLOC_CAP_DMA);
    if (!buf) {
        return;
    }

    for (int row = 0; row < 8; row++) {
        for (int sy = 0; sy < scale; sy++) {
            for (int col = 0; col < 8; col++) {
                uint16_t color = (glyph[row] & (1 << (7 - col))) ? fg : bg;
                for (int sx = 0; sx < scale; sx++) {
                    buf[(row * scale + sy) * char_w + col * scale + sx] = color;
                }
            }
        }
    }

    if (x + char_w <= LCD_H_RES && y + char_h <= LCD_V_RES) {
        esp_lcd_panel_draw_bitmap(ctx->panel, x, y, x + char_w, y + char_h, buf);
    }
    free(buf);
}

static void lcd_test_draw_text(lcd_test_ctx_t *ctx, int x, int y, const char *text, uint16_t fg, uint16_t bg, int scale)
{
    int cursor_x = x;
    const int char_w = 8 * scale;
    for (const char *p = text; *p != '\0'; p++) {
        if (*p == '\n') {
            cursor_x = x;
            y += 8 * scale;
            continue;
        }
        lcd_test_draw_char(ctx, cursor_x, y, *p, fg, bg, scale);
        cursor_x += char_w;
    }
}

static void lcd_test_show_text(lcd_test_ctx_t *ctx)
{
    lcd_test_fill_color(ctx, LCD_COLOR_BLACK);
    lcd_test_draw_text(ctx, 10, 20, "ST7789 JPG TEST FAILED", LCD_COLOR_GREEN, LCD_COLOR_BLACK, 2);
    // lcd_test_draw_text(ctx, 10, 60, CONFIG_LCD_TEST_TEXT_LINE2, LCD_COLOR_WHITE, LCD_COLOR_BLACK, 2);
    // lcd_test_draw_text(ctx, 10, 100, CONFIG_LCD_TEST_TEXT_LINE3, LCD_COLOR_CYAN, LCD_COLOR_BLACK, 2);
    ESP_LOGI(TAG, "Text test displayed");
}

#if CONFIG_LCD_TEST_MODE_JPEG
static esp_err_t lcd_test_show_jpeg(lcd_test_ctx_t *ctx)
{
    const size_t jpg_size = test_image_jpg_end - test_image_jpg_start;
    uint16_t *pixels = heap_caps_malloc(LCD_H_RES * LCD_V_RES * sizeof(uint16_t), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!pixels) {
        pixels = heap_caps_malloc(LCD_H_RES * LCD_V_RES * sizeof(uint16_t), MALLOC_CAP_DMA);
    }
    ESP_RETURN_ON_FALSE(pixels, ESP_ERR_NO_MEM, TAG, "jpeg output buffer alloc failed");

    esp_jpeg_image_cfg_t jpeg_cfg = {
        .indata = (uint8_t *)test_image_jpg_start,
        .indata_size = jpg_size,
        .outbuf = (uint8_t *)pixels,
        .outbuf_size = LCD_H_RES * LCD_V_RES * sizeof(uint16_t),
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

    lcd_test_fill_color(ctx, LCD_COLOR_BLACK);

    const int draw_w = (outimg.width > LCD_H_RES) ? LCD_H_RES : outimg.width;
    const int draw_h = (outimg.height > LCD_V_RES) ? LCD_V_RES : outimg.height;
    const int x_off = (LCD_H_RES - draw_w) / 2;
    const int y_off = (LCD_V_RES - draw_h) / 2;

    for (int y = 0; y < draw_h; y += LCD_FLUSH_LINES) {
        int h = LCD_FLUSH_LINES;
        if (y + h > draw_h) {
            h = draw_h - y;
        }
        for (int row = 0; row < h; row++) {
            memcpy(&ctx->line_buf[row * draw_w],
                   &pixels[(y + row) * outimg.width],
                   draw_w * sizeof(uint16_t));
        }
        esp_lcd_panel_draw_bitmap(ctx->panel, x_off, y_off + y, x_off + draw_w, y_off + y + h, ctx->line_buf);
    }

    free(pixels);
    ESP_LOGI(TAG, "JPEG displayed (%dx%d)", outimg.width, outimg.height);
    return ESP_OK;
}
#endif



void lcd_screen_test_run(void)
{
    lcd_test_ctx_t ctx = {0};
    esp_err_t err = lcd_test_panel_init(&ctx);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LCD init failed: %s", esp_err_to_name(err));
        return;
    }

#if CONFIG_LCD_TEST_MODE_COLOR_BARS
    lcd_test_show_color_bars(&ctx);
#elif CONFIG_LCD_TEST_MODE_JPEG
    err = lcd_test_show_jpeg(&ctx);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "JPEG test failed, showing text fallback");
        lcd_test_show_text(&ctx);
    }
#else
    lcd_test_show_text(&ctx);
#endif

    ESP_LOGI(TAG, "LCD test complete");
}
