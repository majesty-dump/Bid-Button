#include "http.h"



// Base seerver info
#define WEB_SERVER "172.17.33.10"
#define WEB_PORT "5000"
#define BASE_URL_ENDPOINT PING_ENDPOINT

#define BASE_URL "http://" WEB_SERVER ":" WEB_PORT

extern hyperborea_http_controller_context_t g_http_client_context;

void config_http_client_init(void);
