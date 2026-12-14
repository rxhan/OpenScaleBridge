#include "runalyze.hpp"

#include <cstring>
#include <strings.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>

namespace osb {
namespace {
esp_err_t onEvent(esp_http_client_event_t* event) {
    if (event->event_id != HTTP_EVENT_ON_HEADER ||
        strcasecmp(event->header_key, "Retry-After") != 0) return ESP_OK;
    uint32_t seconds = 0;
    for (const char* c = event->header_value; *c; ++c) {
        if (*c < '0' || *c > '9') return ESP_OK;
        seconds = seconds > 8640 ? 86400 : seconds * 10 + unsigned(*c - '0');
    }
    auto& result = *static_cast<HttpResult*>(event->user_data);
    result.retryAfter = seconds > 86400 ? 86400 : seconds;
    return ESP_OK;
}
}

HttpResult runalyzeRequest(const char* token, const char* payload) {
    HttpResult result;
    if (!validToken(token) || !token[0]) return result;
    esp_http_client_config_t config{};
    config.url = payload ? "https://runalyze.com/api/v1/metrics/bodyComposition"
                         : "https://runalyze.com/api/v1/ping";
    config.crt_bundle_attach = esp_crt_bundle_attach;
    config.timeout_ms = 7000;
    config.disable_auto_redirect = true;
    config.event_handler = onEvent;
    config.user_data = &result;
    const auto client = esp_http_client_init(&config);
    if (!client) return result;

    const int length = payload ? int(std::strlen(payload)) : 0;
    if (esp_http_client_set_method(client, payload ? HTTP_METHOD_POST : HTTP_METHOD_GET) == ESP_OK &&
        esp_http_client_set_header(client, "token", token) == ESP_OK &&
        esp_http_client_set_header(client, "Accept", "application/json") == ESP_OK &&
        (!payload || esp_http_client_set_header(client, "Content-Type", "application/json") == ESP_OK) &&
        esp_http_client_open(client, length) == ESP_OK) {
        result.attempted = true;
        if ((!payload || esp_http_client_write(client, payload, length) == length) &&
            esp_http_client_fetch_headers(client) >= 0) {
            result.status = esp_http_client_get_status_code(client);
        }
    }
    esp_http_client_cleanup(client);
    return result;
}
}
