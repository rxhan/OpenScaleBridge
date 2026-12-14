#pragma once
#include "nvs.h"

enum { HTTP_EVENT_ON_HEADER };
enum { HTTP_METHOD_GET, HTTP_METHOD_POST };
struct esp_http_client_event_t {
    int event_id;
    const char* header_key;
    const char* header_value;
    void* user_data;
};
struct esp_http_client_config_t {
    const char* url;
    int (*crt_bundle_attach)(void*);
    int timeout_ms;
    bool disable_auto_redirect;
    int (*event_handler)(esp_http_client_event_t*);
    void* user_data;
};
using esp_http_client_handle_t = int;
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t*);
int esp_http_client_set_method(esp_http_client_handle_t, int);
int esp_http_client_set_header(esp_http_client_handle_t, const char*, const char*);
int esp_http_client_open(esp_http_client_handle_t, int);
int esp_http_client_write(esp_http_client_handle_t, const char*, int);
int esp_http_client_fetch_headers(esp_http_client_handle_t);
int esp_http_client_get_status_code(esp_http_client_handle_t);
void esp_http_client_cleanup(esp_http_client_handle_t);
