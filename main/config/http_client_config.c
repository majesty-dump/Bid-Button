#include "http_client_config.h"



hyperborea_http_controller_context_t g_http_client_context;


void config_http_client_init(void) {
    strcpy(g_http_client_context.config.base_url, BASE_URL);
    
    strcpy(g_http_client_context.config.target_url, BASE_URL);

    g_http_client_context.config.esp_http_client.url = g_http_client_context.config.target_url;

    g_http_client_context.config.esp_http_client.keep_alive_enable = false;
    
    g_http_client_context.config.request_retries_count = 0;
}