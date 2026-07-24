/* WiFi station Example

   This example code is in the Public Domain (or CC0 licensed, at your option.)

   Unless required by applicable law or agreed to in writing, this
   software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
   CONDITIONS OF ANY KIND, either express or implied.
*/


/* The examples use WiFi configuration that you can set via project configuration menu

   If you'd rather not, just change the below entries to strings with
   the config you want - ie #define EXAMPLE_WIFI_SSID "mywifissid"
*/

#include "main.h"
#include "esp_pm.h"
#include "driver/gpio.h"

#include "config/lcd_config.h"
#include "config/nvm_config.h"
#include "config/bid_watcher_config.h"

#include "config/http_client_config.h"
#include "config/wifi_config.h"

#define TEST_WIFI_HTTP_CLIENT (1)
#define TEST_LCD_SCREEN (1)
#define TEST_NVM (1)
#define TEST_HTTP_CLIENT (1)

#define BLINK_GPIO GPIO_NUM_2


/* FreeRTOS event group to signal when we are connected*/
static EventGroupHandle_t s_wifi_event_group;

/* The event group allows multiple bits for each event, but we only care about two events:
 * - we are connected to the AP with an IP
 * - we failed to connect after the maximum amount of retries */
#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static const char *TAG = "wifi station";

static int s_retry_num = 0;

static void setup_light_sleep_with_wifi_modem_sleep(void)
{
#if CONFIG_PM_ENABLE
    esp_pm_config_t pm_config = {
        .max_freq_mhz = CONFIG_ESP_DEFAULT_CPU_FREQ_MHZ,
        .min_freq_mhz = 80,
#if CONFIG_FREERTOS_USE_TICKLESS_IDLE
        .light_sleep_enable = true,
#endif
    };
    ESP_ERROR_CHECK(esp_pm_configure(&pm_config));
    ESP_LOGI(TAG, "Power management configured (WiFi modem sleep + light sleep)");
#else
    ESP_LOGW(TAG, "CONFIG_PM_ENABLE is disabled; skipping light sleep setup");
#endif
}


static void event_handler(void* arg, esp_event_base_t event_base,
                                int32_t event_id, void* event_data)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        if (s_retry_num < DEFAULT_ESP_MAXIMUM_RETRY) {
            esp_wifi_connect();
            s_retry_num++;
            ESP_LOGI(TAG, "retry to connect to the AP");
        } else {
            xEventGroupSetBits(s_wifi_event_group, WIFI_FAIL_BIT);
        }
        ESP_LOGI(TAG,"connect to the AP fail");
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t* event = (ip_event_got_ip_t*) event_data;
        ESP_LOGI(TAG, "got ip:" IPSTR, IP2STR(&event->ip_info.ip));
        s_retry_num = 0;
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_BEACON_OFFSET_UNSTABLE) {
        wifi_event_sta_beacon_offset_unstable_t* event = (wifi_event_sta_beacon_offset_unstable_t*)event_data;
        ESP_LOGI(TAG, "unstable sample, beacon success rate: %.4f", event->beacon_success_rate);
#if CONFIG_EXAMPLE_POWER_SAVE_RESAMPLE
        esp_wifi_beacon_offset_sample_beacon();
#endif
    }
}

void wifi_init_sta(void)
{
    s_wifi_event_group = xEventGroupCreate();

    ESP_ERROR_CHECK(esp_netif_init());

    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    esp_event_handler_instance_t instance_any_id;
    esp_event_handler_instance_t instance_got_ip;
    ESP_ERROR_CHECK(esp_event_handler_instance_register(WIFI_EVENT,
                                                        ESP_EVENT_ANY_ID,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_any_id));
    ESP_ERROR_CHECK(esp_event_handler_instance_register(IP_EVENT,
                                                        IP_EVENT_STA_GOT_IP,
                                                        &event_handler,
                                                        NULL,
                                                        &instance_got_ip));

    wifi_config_t wifi_config = {
        .sta = {
            .ssid = DEFAULT_ESP_WIFI_SSID,
            .password = DEFAULT_ESP_WIFI_PASS,
            /* Authmode threshold resets to WPA2 as default if password matches WPA2 standards (password len => 8).
             * If you want to connect the device to deprecated WEP/WPA networks, Please set the threshold value
             * to WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK and set the password with length and format matching to
             * WIFI_AUTH_WEP/WIFI_AUTH_WPA_PSK standards.
             */
            .threshold.authmode = ESP_WIFI_SCAN_AUTH_MODE_THRESHOLD,
            .sae_pwe_h2e = ESP_WIFI_SAE_MODE,
            .sae_h2e_identifier = EXAMPLE_H2E_IDENTIFIER,
#ifdef CONFIG_ESP_WIFI_WPA3_COMPATIBLE_SUPPORT
            .disable_wpa3_compatible_mode = 0,
#endif
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA) );
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config) );
    ESP_ERROR_CHECK(esp_wifi_start() );

    esp_wifi_set_ps(WIFI_PS_MAX_MODEM);

    /* Waiting until either the connection is established (WIFI_CONNECTED_BIT) or connection failed for the maximum
     * number of re-tries (WIFI_FAIL_BIT). The bits are set by event_handler() (see above) */
    EventBits_t bits = xEventGroupWaitBits(s_wifi_event_group,
            WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
            pdFALSE,
            pdFALSE,
            portMAX_DELAY);

    /* xEventGroupWaitBits() returns the bits before the call returned, hence we can test which event actually
     * happened. */
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG, "connected to ap SSID:%s password:%s",
                 DEFAULT_ESP_WIFI_SSID, DEFAULT_ESP_WIFI_PASS);
    } else if (bits & WIFI_FAIL_BIT) {
        ESP_LOGI(TAG, "Failed to connect to SSID:%s, password:%s",
                 DEFAULT_ESP_WIFI_SSID, DEFAULT_ESP_WIFI_PASS);
    } else {
        ESP_LOGE(TAG, "UNEXPECTED EVENT");
    }
}

void test_nvm(void) {
    char test[16];
    size_t test_len = sizeof(test);

    ESP_LOGI(TAG, "Initialize NVM");
    ESP_ERROR_CHECK(nvm_init(&g_nvm_ctx));

    ESP_LOGI(TAG, "Trying to getstring");
    ESP_ERROR_CHECK(nvm_get_str(&g_nvm_ctx, "key_test", test, &test_len));
    ESP_LOGI(TAG, "String GOT: %s", test);

    ESP_LOGI(TAG, "Set string");
    nvm_set_str(&g_nvm_ctx, "key_test", "1");
    test_len = sizeof(test);
    ESP_LOGI(TAG, "Read string");
    nvm_get_str(&g_nvm_ctx, "key_test", test, &test_len);
    ESP_LOGI(TAG, "STRING GOT: %s", test);
}

void test_lcd(void) {
    ESP_LOGI(TAG, "Running ST7789 LCD screen test");
    ESP_ERROR_CHECK(lcd_init(&g_lcd_ctx));
    for (int i = 0; i < 0xFFFF; i++) {
        lcd_fill_color(&g_lcd_ctx, (uint16_t)i*10);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    lcd_deinit(&g_lcd_ctx);
}


void app_main(void)
{
    ESP_ERROR_CHECK(bid_watcher_init(&g_bid_watcher_ctx));

    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
      ESP_ERROR_CHECK(nvs_flash_erase());
      ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    ESP_LOGI(TAG, "Light sleep initialized");
    setup_light_sleep_with_wifi_modem_sleep();

    ESP_LOGI(TAG, "ESP_WIFI_MODE_STA");
    wifi_init_sta();

    ESP_LOGI(TAG, "Generate default http client context");
    config_http_client_init();

    ESP_LOGI(TAG, "Initialize HTTP client");
    bool http_client_initialized = http_controller_init(&g_http_client_context);
    
    if (!http_client_initialized) {
        ESP_LOGE(TAG, "Failed to initialize HTTP client");
        return;
    }

    // gpio_config_t test_config = {};
    // test_config.mode = GPIO_MODE_OUTPUT;
    // test_config.intr_type = GPIO_INTR_DISABLE;
    // test_config.pin_bit_mask = (1ULL << BLINK_GPIO);
    // test_config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    // test_config.pull_up_en = GPIO_PULLUP_DISABLE;
    // ESP_ERROR_CHECK(gpio_config(&test_config));
    // ESP_ERROR_CHECK(gpio_set_level(BLINK_GPIO, 1));

    // ESP_LOGI(TAG, "Starting gpio loop...");

    // while (1) {
    //     ESP_ERROR_CHECK(gpio_set_level(BLINK_GPIO, 0));
    //     vTaskDelay(pdMS_TO_TICKS(1000));
    //     ESP_ERROR_CHECK(gpio_set_level(BLINK_GPIO, 1));
    //     vTaskDelay(pdMS_TO_TICKS(1000));
    // }

    #if TEST_NVM
    // test_nvm();
    #endif

    #if TEST_LCD_SCREEN
    // test_lcd();
    #endif



}
