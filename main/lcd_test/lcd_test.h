#pragma once

/**
 * ST7789 LCD screen test using ESP-IDF esp_lcd driver.
 *
 * Configure pins and test mode in menuconfig: "LCD Screen Test (ST7789)".
 *
 * JPEG mode: place your image at main/lcd_test/test_image.jpg (baseline JPEG,
 * not progressive). Image is embedded at build time via EMBED_TXTFILES.
 */
void lcd_screen_test_run(void);
