#include "domain.hpp"
#include "runalyze.hpp"
#include "storage.hpp"
#include "version.hpp"
#include "esp_http_client.h"

#include <cassert>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace osb;

namespace {
using Partition = std::map<std::string, std::vector<uint8_t>>;
Partition durable[3];
Partition staged[3];
bool failCommit = false;

esp_http_client_config_t http{};
int httpMethod, httpCode = 201, openResult = 0, headersResult = 0;
std::map<std::string, std::string> httpHeaders;
std::string body;

void put32(uint8_t* result, uint32_t value) {
    for (unsigned i = 0; i < 4; ++i) result[i] = uint8_t(value >> (i * 8));
}

Measurement sample() {
    constexpr uint32_t now = 1767225600;
    uint8_t weight[19]{0x1d, 0x4c, 0x1d};
    uint8_t bodyFrame[19]{0x6f};
    put32(weight + 5, now - ScaleEpoch);
    put32(bodyFrame + 1, now - ScaleEpoch);
    weight[13] = bodyFrame[5] = 2;
    bodyFrame[6] = 0x08;
    bodyFrame[7] = 0x07;
    bodyFrame[8] = 0x96;
    bodyFrame[9] = 0xf0;
    bodyFrame[12] = 0x23;
    bodyFrame[14] = 0x1e;
    Measurement measurement;
    BodyFrame composition;
    assert(!decodeWeight(weight, 13, measurement));
    assert(!decodeWeight(bodyFrame, sizeof(bodyFrame), measurement));
    assert(!decodeBody(weight, sizeof(weight), composition));
    assert(decodeWeight(weight, sizeof(weight), measurement));
    assert(decodeBody(bodyFrame, sizeof(bodyFrame), composition));
    assert(merge(measurement, composition));
    ++composition.scaleUser;
    assert(!merge(measurement, composition));
    assert(measurement.centiKg == 7500);
    assert(measurement.fat.number == 15 && measurement.fat.origin == Origin::Scale);
    assert(measurement.water.origin == Origin::Missing);
    assert(measurement.bmr.number == 1800);
    assert(measurement.boneKg.number == 3);
    measurement.unixTime = scaleTime(measurement.stamp, now);
    assert(measurement.unixTime == now);
    assert(scaleTime(now, now) == now);
    assert(scaleTime(UINT32_MAX, now) == 0);
    assert(scaleTime(measurement.stamp, 0) == 0);
    return measurement;
}

void domainTests(Measurement measurement) {
    UserMatch users[] = {{10, 2, true, 6000, 8000, 7400}, {20, 1, true, 6500, 8500, 7700}};
    assert(assign(measurement, users, 2) == 10);
    users[0].enabled = false;
    assert(assign(measurement, users, 2) == 0);
    users[0].enabled = true;
    measurement.scaleUser = 0;
    assert(assign(measurement, users, 2) == 10);
    users[1].lastWeight = 7550;
    assert(assign(measurement, users, 2) == 0);
    users[1].lastWeight = 0;
    assert(assign(measurement, users, 2) == 0);
    assert(validMac("02:00:00:00:00:01"));
    assert(!validMac("02-00-00-00-00-01"));
    assert(!validHostname("-bad"));
    assert(validHostname("openscalebridge"));
    assert(!validToken("bad\r\nheader"));
    assert(retryDelay(0, 0) == 15);
    assert(retryDelay(1000, 0) == 3600);
    assert(retryDelay(1, 120) == 120);
    Version first, second;
    assert(parseVersion("0.1.0-dev", first));
    assert(parseVersion("0.1.0", second));
    assert(newerVersion(second, first));
    assert(!newerVersion(first, second));
    assert(!parseVersion("0.01.0", first));
    assert(!parseVersion("70000.0.0", first));
}

void exporterTests(const Measurement& measurement) {
    char payload[256];
    assert(runalyzePayload(measurement, 15, payload, sizeof(payload)));
    assert(std::strstr(payload, "\"date_time\":\"2026-01-01T00:00:00Z\""));
    assert(std::strstr(payload, "\"weight\":75.00"));
    assert(std::strstr(payload, "\"bone_percentage\":4.00"));
    assert(!std::strstr(payload, "water_percentage"));
    assert(runalyzePayload(measurement, 0, payload, sizeof(payload)));
    assert(!std::strstr(payload, "_percentage"));
    assert(!runalyzePayload(measurement, 15, payload, 30));
    assert(runalyzePayload(measurement, 15, payload, sizeof(payload)));
    const auto sent = runalyzeRequest("synthetic-token", payload);
    assert(sent.attempted && classifyHttp(sent.status, sent.attempted) == ExportState::Sent);
    assert(httpMethod == HTTP_METHOD_POST && body == payload);
    assert(httpHeaders["token"] == "synthetic-token");
    assert(httpHeaders["Content-Type"] == "application/json");
    assert(std::strstr(http.url, "/metrics/bodyComposition"));
    httpCode = 429;
    const auto limited = runalyzeRequest("synthetic-token", payload);
    assert(limited.retryAfter == 120 && classifyHttp(limited.status, limited.attempted) == ExportState::Pending);
    httpCode = 401;
    const auto unauthorized = runalyzeRequest("synthetic-token", nullptr);
    assert(unauthorized.status == 401 && httpMethod == HTTP_METHOD_GET && std::strstr(http.url, "/ping"));
    assert(classifyHttp(unauthorized.status, unauthorized.attempted) == ExportState::Rejected);
    headersResult = -1;
    const auto interrupted = runalyzeRequest("synthetic-token", payload);
    assert(classifyHttp(interrupted.status, interrupted.attempted) == ExportState::Uncertain);
    openResult = -1;
    const auto offline = runalyzeRequest("synthetic-token", payload);
    assert(classifyHttp(offline.status, offline.attempted) == ExportState::Pending);
}

void storageTests(Measurement measurement) {
    constexpr auto device = "02:00:00:00:00:01";
    Storage first;
    assert(first.begin());
    first.settings.queueLimit = 1;
    auto& user = first.settings.users[0];
    user.match = {42, 2, true, 0, 0, 0};
    std::strcpy(user.token, "synthetic-token");
    user.exportEnabled = true;
    user.destinationRevision = 17;
    assert(first.saveSettings(first.settings));
    failCommit = true;
    assert(first.add(device, measurement) == StoreResult::Error);
    assert(first.used == 0);
    failCommit = false;
    assert(first.add(device, measurement) == StoreResult::Saved);
    assert(first.add(device, measurement) == StoreResult::Duplicate);
    auto sending = first.records[0];
    assert(sending.owner == 42 && sending.destinationRevision == 17 && sending.state == ExportState::Pending);
    sending.state = ExportState::Sending;
    assert(first.write(0, sending));
    Storage restarted;
    assert(restarted.begin());
    assert(restarted.settings.users[0].match.id == 42);
    assert(restarted.records[0].state == ExportState::Uncertain);
    auto incoming = measurement;
    ++incoming.unixTime;
    ++incoming.stamp;
    assert(restarted.add(device, incoming) == StoreResult::Full);
    sending.state = ExportState::Sent;
    assert(restarted.write(0, sending));
    assert(restarted.add(device, incoming) == StoreResult::Saved);
    assert(restarted.add(device, measurement) == StoreResult::Duplicate);
    assert(restarted.erase());
    Storage reset;
    assert(reset.begin() && !reset.settings.provisioned && reset.used == 0);
}
}

int nvs_open(const char*, int, nvs_handle_t* result) { *result = 1; return ESP_OK; }
int nvs_open_from_partition(const char*, const char*, int, nvs_handle_t* result) { *result = 2; return ESP_OK; }
int nvs_flash_init_partition(const char*) { return ESP_OK; }
int nvs_set_blob(nvs_handle_t id, const char* key, const void* input, size_t size) {
    const auto* begin = static_cast<const uint8_t*>(input);
    staged[id][key] = std::vector<uint8_t>(begin, begin + size);
    return ESP_OK;
}
int nvs_get_blob(nvs_handle_t id, const char* key, void* output, size_t* size) {
    const auto it = durable[id].find(key);
    if (it == durable[id].end()) return ESP_ERR_NVS_NOT_FOUND;
    if (*size < it->second.size()) return ESP_ERR_NVS_INVALID_LENGTH;
    *size = it->second.size();
    std::memcpy(output, it->second.data(), *size);
    return ESP_OK;
}
int nvs_commit(nvs_handle_t id) {
    if (failCommit) {
        staged[id] = durable[id];
        return 3;
    }
    durable[id] = staged[id];
    return ESP_OK;
}
int nvs_get_u8(nvs_handle_t id, const char* key, uint8_t* data) {
    size_t size = sizeof(*data);
    return nvs_get_blob(id, key, data, &size);
}
int nvs_set_u8(nvs_handle_t id, const char* key, uint8_t data) { return nvs_set_blob(id, key, &data, sizeof(data)); }
int nvs_get_u32(nvs_handle_t id, const char* key, uint32_t* data) {
    size_t size = sizeof(*data);
    return nvs_get_blob(id, key, data, &size);
}
int nvs_set_u32(nvs_handle_t id, const char* key, uint32_t data) { return nvs_set_blob(id, key, &data, sizeof(data)); }
int nvs_erase_key(nvs_handle_t id, const char* key) {
    return staged[id].erase(key) ? ESP_OK : ESP_ERR_NVS_NOT_FOUND;
}
int nvs_erase_all(nvs_handle_t id) { staged[id].clear(); return ESP_OK; }

int esp_crt_bundle_attach(void*) { return ESP_OK; }
esp_http_client_handle_t esp_http_client_init(const esp_http_client_config_t* config) {
    http = *config;
    assert(http.crt_bundle_attach && http.disable_auto_redirect && http.timeout_ms > 0);
    httpHeaders.clear();
    return 1;
}
int esp_http_client_set_method(esp_http_client_handle_t, int method) { httpMethod = method; return ESP_OK; }
int esp_http_client_set_header(esp_http_client_handle_t, const char* key, const char* value) {
    httpHeaders[key] = value;
    return ESP_OK;
}
int esp_http_client_open(esp_http_client_handle_t, int) { return openResult; }
int esp_http_client_write(esp_http_client_handle_t, const char* data, int length) {
    body.assign(data, size_t(length));
    return length;
}
int esp_http_client_fetch_headers(esp_http_client_handle_t) {
    if (httpCode == 429) {
        esp_http_client_event_t event{HTTP_EVENT_ON_HEADER, "Retry-After", "120", http.user_data};
        http.event_handler(&event);
    }
    return headersResult;
}
int esp_http_client_get_status_code(esp_http_client_handle_t) { return httpCode; }
void esp_http_client_cleanup(esp_http_client_handle_t) {}

int main() {
    const auto measurement = sample();
    domainTests(measurement);
    exporterTests(measurement);
    storageTests(measurement);
}
