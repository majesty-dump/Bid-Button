#pragma once

#include "nvm/nvm.h"

/* NVS namespace for station network / app parameters */
#define NVM_NAMESPACE          "station"

/* ESP-IDF NVS key max is 15 chars (excluding null) */
#define NVM_MAX_KEY_LEN        15

/* Soft cap for blob/string payloads (SSID/password/certs stay well under this) */
#define NVM_MAX_VALUE_LEN      512

/* Well-known keys for network parameters */
#define NVM_KEY_WIFI_SSID      "wifi_ssid"
#define NVM_KEY_WIFI_PASS      "wifi_pass"

extern nvm_ctx_t g_nvm_ctx;
