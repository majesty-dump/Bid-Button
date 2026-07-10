#include "http_client_config.h"


// Base seerver info
#define WEB_SERVER "172.17.33.10"
#define WEB_PORT "5000"
#define BASE_URL_ENDPOINT PING_ENDPOINT

#define BASE_URL "http://" WEB_SERVER ":" WEB_PORT


hyperborea_http_controller_context_t g_http_client_context;


void config_http_client_init(void) {
    strcpy(g_http_client_context.config.base_url, BASE_URL);
    
    strcpy(g_http_client_context.config.target_url, BASE_URL);

    g_http_client_context.config.esp_http_client.url = g_http_client_context.config.target_url;

    g_http_client_context.config.esp_http_client.keep_alive_enable = false;
    
    g_http_client_context.config.request_retries_count = 0;
}