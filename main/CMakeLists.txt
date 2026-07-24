set(requires esp-tls nvs_flash esp_event esp_wifi esp_netif esp_http_client esp_pm esp_hw_support esp_lcd driver)

set(embed_files howsmyssl_com_root_cert.pem)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/lcd_test/test_image.jpg")
    list(APPEND embed_files lcd_test/test_image.jpg)
endif()

idf_component_register(SRCS "main.c" "http_client/http.c" "config/http_client_config.c"
                            "config/lcd_config.c" "lcd/lcd.c" "lcd_test/lcd_test.c"
                            "config/nvm_config.c" "nvm/nvm.c"
                            "config/bid_watcher_config.c" "buisness/bid_watcher.c"
                    PRIV_REQUIRES ${requires}
                    INCLUDE_DIRS "." "http_client" "config" "lcd" "lcd_test" "nvm" "buisness"
                    EMBED_TXTFILES ${embed_files})
