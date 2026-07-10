| Supported Target | ESP32-C6 |
| ---------------- | -------- |

# Station

ESP32-C6 firmware for a Wi-Fi station with HTTP client, ST7789 LCD, and NVS-backed parameter storage.

## Features

- **Wi-Fi STA** — connect to an AP (SSID/password via `menuconfig` or NVM keys)
- **HTTP client** — outbound requests to a configured base URL
- **LCD** — ST7789 over SPI (`main/lcd/`)
- **NVM** — key/value blobs and strings in flash (`main/nvm/`), e.g. `wifi_ssid` / `wifi_pass`

## Requirements

- [ESP-IDF](https://docs.espressif.com/projects/esp-idf/en/latest/esp32c6/get-started/index.html) with ESP32-C6 support
- Target board: **ESP32-C6** only

## Configure

```bash
idf.py set-target esp32c6
idf.py menuconfig
```

Under **Example Configuration**:

- Set Wi-Fi SSID and password (or store them later via NVM)
- Adjust retries / WPA3 options as needed

Defaults live in `sdkconfig.defaults` (power management, tickless idle, SoftAP disabled).

## Build and flash

```bash
idf.py -p PORT build flash monitor
```

Exit the serial monitor with `Ctrl-]`.

## Project layout

```
main/
  main.c                 App entry, Wi-Fi bring-up
  config/                Board and module configs (LCD, NVM, Wi-Fi, HTTP)
  lcd/                   ST7789 driver
  lcd_test/              LCD test helpers / assets
  nvm/                   Non-volatile key/value storage (NVS wrapper)
  http_client/           HTTP client controller
```

## NVM usage

```c
#include "config/nvm_config.h"

ESP_ERROR_CHECK(nvm_init(&g_nvm_ctx));
ESP_ERROR_CHECK(nvm_set_str(&g_nvm_ctx, NVM_KEY_WIFI_SSID, "myssid"));
ESP_ERROR_CHECK(nvm_set_str(&g_nvm_ctx, NVM_KEY_WIFI_PASS, "mypassword"));
```

## LCD pins (default)

Defined in `main/config/lcd_config.h` (SPI2): SCLK 6, MOSI 7, CS 10, DC 11, RST 8, backlight 4.

## Troubleshooting

Confirm the IDF target is ESP32-C6 (`idf.py set-target esp32c6`) and that `sdkconfig` reports `CONFIG_IDF_TARGET="esp32c6"`.
