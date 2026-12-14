#include "app.hpp"
#include "ota.hpp"
#include "diagnostics.hpp"
#include "version.hpp"
#include "web_assets.hpp"

#include <WiFi.h>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <strings.h>
#include <esp_app_format.h>
#include <esp_crt_bundle.h>
#include <esp_http_client.h>
#include <esp_ota_ops.h>
#include <mbedtls/base64.h>
#include <mbedtls/pk.h>
#include <mbedtls/sha256.h>

namespace osb {
namespace {
constexpr unsigned MaxManifest = 2048;
constexpr char Layout[] = "ab-nvs-v1";
struct Manifest {
    char version[20]{};
    char notes[513]{};
    uint8_t digest[32]{};
    size_t size = 0;
};
struct Redirect {
    char url[1536]{};
};
std::atomic<bool> busy{false};
std::atomic<const char*> stage{"idle"};
std::atomic<unsigned> percent{0};
portMUX_TYPE manifestLock = portMUX_INITIALIZER_UNLOCKED;
Manifest candidate;

int unhex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

bool verifyManifest(const char* data, size_t length, Manifest& manifest) {
    if (!ReleaseKey[0] || length > MaxManifest) return false;
    JsonDocument doc;
    if (deserializeJson(doc, data, length, DeserializationOption::NestingLimit(3))) return false;
    const auto json = doc.as<JsonObjectConst>();
    const char* version = json["version"] | "";
    const char* hash = json["sha256"] | "";
    const char* signature = json["signature"] | "";
    const char* notes = json["notes"] | "";
    Version next, current;
    if (!json["size"].is<uint32_t>() || json["variant"] != FirmwareVariant || json["layout"] != Layout ||
        !parseVersion(version, next) || next.development ||
        !parseVersion(FirmwareVersion, current) || !newerVersion(next, current) ||
        std::strlen(hash) != 64 || std::strlen(notes) >= sizeof(manifest.notes) ||
        std::strcspn(notes, "\r") != std::strlen(notes)) return false;
    auto size = json["size"].as<uint32_t>();
    const auto* first = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_0, nullptr);
    const auto* second = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_APP_OTA_1, nullptr);
    if (!first || !second || size < sizeof(esp_image_header_t) || size > FirmwareSlotBytes ||
        first->size != FirmwareSlotBytes || second->size != FirmwareSlotBytes ||
        first->address != FirmwareFirstAddress || second->address != FirmwareSecondAddress ||
        ESP.getFlashChipSize() != FirmwareFlashBytes) return false;
    for (unsigned i = 0; i < sizeof(manifest.digest); ++i) {
        const int hi = unhex(hash[2 * i]);
        const int lo = unhex(hash[2 * i + 1]);
        if (hi < 0 || lo < 0) return false;
        manifest.digest[i] = uint8_t(hi * 16 + lo);
    }
    uint8_t sig[80]{};
    size_t sigLength = 0;
    if (mbedtls_base64_decode(sig, sizeof(sig), &sigLength,
        reinterpret_cast<const unsigned char*>(signature), std::strlen(signature)) != 0) return false;
    char signedText[800];
    const int written = std::snprintf(signedText, sizeof(signedText), "%s\n%s\n%s\n%lu\n%s\n%s",
        Layout, FirmwareVariant, version, static_cast<unsigned long>(size), hash, notes);
    if (written <= 0 || size_t(written) >= sizeof(signedText)) return false;
    uint8_t digest[32];
    if (mbedtls_sha256(reinterpret_cast<const uint8_t*>(signedText), size_t(written), digest, 0) != 0) return false;
    mbedtls_pk_context key;
    mbedtls_pk_init(&key);
    const bool valid = mbedtls_pk_parse_public_key(&key,
        reinterpret_cast<const uint8_t*>(ReleaseKey), sizeof(ReleaseKey)) == 0 &&
        mbedtls_pk_verify(&key, MBEDTLS_MD_SHA256, digest, sizeof(digest), sig, sigLength) == 0;
    mbedtls_pk_free(&key);
    if (!valid) return false;
    std::snprintf(manifest.version, sizeof(manifest.version), "%s", version);
    std::snprintf(manifest.notes, sizeof(manifest.notes), "%s", notes);
    manifest.size = size;
    return true;
}

bool readExactly(void* context, int (*read)(void*, char*, size_t), char* buffer, size_t size) {
    size_t offset = 0;
    const uint32_t started = millis();
    while (offset < size && millis() - started < 12000) {
        const int count = read(context, buffer + offset, size - offset);
        if (count <= 0) return false;
        offset += size_t(count);
    }
    return offset == size;
}

const char* writeFirmware(const Manifest& manifest, void* context, int (*read)(void*, char*, size_t)) {
    uint8_t buffer[1024];
    esp_image_header_t header;
    if (!readExactly(context, read, reinterpret_cast<char*>(buffer), sizeof(header))) return "header_read_failed";
    std::memcpy(&header, buffer, sizeof(header));
    if (header.magic != ESP_IMAGE_HEADER_MAGIC || header.chip_id != FirmwareChipId ||
        header.spi_size != FirmwareFlashHeader || header.segment_count == 0 || !header.hash_appended) return "invalid_esp_image";
    const auto* partition = esp_ota_get_next_update_partition(nullptr);
    esp_ota_handle_t ota;
    if (!partition || esp_ota_begin(partition, OTA_WITH_SEQUENTIAL_WRITES, &ota) != ESP_OK) return "ota_begin_failed";

    mbedtls_sha256_context sha;
    mbedtls_sha256_init(&sha);
    const char* result = nullptr;
    size_t size = sizeof(header);
    size_t offset = 0;
    const uint32_t started = millis();
    if (mbedtls_sha256_starts(&sha, 0) != 0) result = "integrity_failed";
    while (!result) {
        if (esp_ota_write(ota, buffer, size) != ESP_OK ||
            mbedtls_sha256_update(&sha, buffer, size) != 0) {
            result = "ota_write_failed";
            break;
        }
        offset += size;
        percent = unsigned(offset * 100 / manifest.size);
        if (offset >= manifest.size) break;
        size = std::min(sizeof(buffer), manifest.size - offset);
        if (millis() - started > 240000 || !readExactly(context, read, reinterpret_cast<char*>(buffer), size)) {
            result = "image_read_failed";
        }
    }
    uint8_t digest[32];
    if (!result && (mbedtls_sha256_finish(&sha, digest) != 0 ||
                    std::memcmp(digest, manifest.digest, sizeof(digest)) != 0)) result = "integrity_failed";
    mbedtls_sha256_free(&sha);
    if (result) {
        esp_ota_abort(ota);
        return result;
    }
    if (esp_ota_end(ota) != ESP_OK) return "invalid_esp_image";
    if (esp_ota_set_boot_partition(partition) != ESP_OK) return "boot_selection_failed";
    return nullptr;
}

int readRequest(void* request, char* buffer, size_t length) {
    return httpd_req_recv(static_cast<httpd_req_t*>(request), buffer, length);
}

int readClient(void* client, char* buffer, size_t length) {
    return esp_http_client_read(static_cast<esp_http_client_handle_t>(client), buffer, int(length));
}

esp_err_t onRedirect(esp_http_client_event_t* event) {
    if (!event->user_data || event->event_id != HTTP_EVENT_ON_HEADER || strcasecmp(event->header_key, "Location") != 0) return ESP_OK;
    auto& redirect = *static_cast<Redirect*>(event->user_data);
    const auto length = std::strlen(event->header_value);
    if (length < sizeof(redirect.url)) std::memcpy(redirect.url, event->header_value, length + 1);
    return ESP_OK;
}

bool allowedUrl(const char* url) {
    for (const char* base : {"https://github.com/", "https://release-assets.githubusercontent.com/",
                             "https://objects.githubusercontent.com/"}) {
        if (std::strncmp(url, base, std::strlen(base)) == 0) return true;
    }
    return false;
}

esp_http_client_handle_t openGitHub(const char* firstUrl, int64_t& size) {
    char url[sizeof(Redirect::url)]{};
    std::snprintf(url, sizeof(url), "%s", firstUrl);
    Redirect redirect;
    for (unsigned hop = 0; hop < 4 && allowedUrl(url); ++hop) {
        redirect.url[0] = 0;
        esp_http_client_config_t config{};
        config.url = url;
        config.crt_bundle_attach = esp_crt_bundle_attach;
        config.timeout_ms = 7000;
        config.disable_auto_redirect = true;
        config.event_handler = onRedirect;
        config.user_data = &redirect;
        const auto client = esp_http_client_init(&config);
        if (!client) return nullptr;
        bool follow = false;
        if (esp_http_client_open(client, 0) == ESP_OK) {
            size = esp_http_client_fetch_headers(client);
            const int http = esp_http_client_get_status_code(client);
            if (size > 0 && http == 200) {
                // Detach the callback's local context before returning the client.
                esp_http_client_set_user_data(client, nullptr);
                return client;
            }
            follow = http >= 300 && http < 400 && redirect.url[0] != 0;
        }
        esp_http_client_cleanup(client);
        if (!follow) break;
        std::memcpy(url, redirect.url, std::strlen(redirect.url) + 1);
    }
    return nullptr;
}

const char* releaseCheck() {
    char url[224];
    std::snprintf(url, sizeof(url), "https://github.com/%s/releases/latest/download/openscalebridge-%s.json",
        ReleaseRepo, FirmwareVariant);
    int64_t size = 0;
    const auto client = openGitHub(url, size);
    if (!client) return "manifest_download_failed";
    char data[MaxManifest];
    const bool received = size <= MaxManifest && readExactly(client, readClient, data, size_t(size));
    esp_http_client_cleanup(client);
    Manifest parsed;
    if (!received || !verifyManifest(data, size_t(size), parsed)) return "no_compatible_signed_update";
    portENTER_CRITICAL(&manifestLock);
    candidate = parsed;
    portEXIT_CRITICAL(&manifestLock);
    return "available";
}

const char* releaseInstall() {
    Manifest verified;
    portENTER_CRITICAL(&manifestLock);
    verified = candidate;
    portEXIT_CRITICAL(&manifestLock);
    if (!verified.size) return "check_for_updates_first";
    char url[224];
    std::snprintf(url, sizeof(url),
        "https://github.com/%s/releases/download/v%s/openscalebridge-%s-v%s.bin",
        ReleaseRepo, verified.version, FirmwareVariant, verified.version);
    int64_t length = 0;
    const auto client = openGitHub(url, length);
    if (!client) return "image_download_failed";
    const char* result = size_t(length) == verified.size ? writeFirmware(verified, client, readClient) : "invalid_size";
    esp_http_client_cleanup(client);
    if (result) return result;
    restartRequested = true;
    return "restarting";
}

void releaseWorker(void* operation) {
    const bool install = operation != nullptr;
    xSemaphoreTake(tlsLock, portMAX_DELAY);
    const char* outcome = install ? releaseInstall() : releaseCheck();
    stage = outcome;
    logEvent(LogLevel::Info, "ota", outcome);
    xSemaphoreGive(tlsLock);
    busy = false;
    vTaskDelete(nullptr);
}
}

void otaStatus(JsonObject result) {
    char version[sizeof(candidate.version)];
    char notes[sizeof(candidate.notes)];
    portENTER_CRITICAL(&manifestLock);
    std::memcpy(version, candidate.version, sizeof(version));
    std::memcpy(notes, candidate.notes, sizeof(notes));
    portEXIT_CRITICAL(&manifestLock);
    result["status"] = stage.load();
    result["progress"] = percent.load();
    result["signature_key_configured"] = ReleaseKey[0] != '\0';
    result["github_configured"] = ReleaseRepo[0] != '\0';
    if (version[0]) {
        result["version"] = version;
        result["notes"] = notes;
    }
}

const char* startReleaseOperation(bool install, const char* confirmedVersion) {
    if (!ReleaseKey[0] || !ReleaseRepo[0]) return "release_trust_not_configured";
    if (!currentTime() || WiFi.status() != WL_CONNECTED) return "network_or_clock_unavailable";
    if (busy.exchange(true)) return "ota_busy";
    portENTER_CRITICAL(&manifestLock);
    const bool versionConfirmed = candidate.size && std::strcmp(candidate.version, confirmedVersion) == 0;
    if (!install) candidate = Manifest{};
    portEXIT_CRITICAL(&manifestLock);
    if (install && !versionConfirmed) {
        busy = false;
        return "confirm_checked_version";
    }
    percent = 0;
    stage = install ? "downloading" : "checking";
    if (xTaskCreate(releaseWorker, "release", 12500, install ? &busy : nullptr, 1, nullptr) != pdPASS) {
        busy = false;
        stage = "ota_worker_failed";
        return stage.load();
    }
    return nullptr;
}

esp_err_t uploadFirmware(httpd_req_t* request) {
    if (!ReleaseKey[0]) return httpd_resp_send_err(request, HTTPD_403_FORBIDDEN, "release_trust_not_configured");
    if (request->content_len > FirmwareSlotBytes + MaxManifest + 2 || request->content_len < 2) {
        httpd_resp_set_status(request, "413 Payload Too Large");
        return httpd_resp_sendstr(request, "invalid_upload_size");
    }
    if (busy.exchange(true)) {
        httpd_resp_set_status(request, "503 Service Unavailable");
        return httpd_resp_sendstr(request, "ota_busy");
    }
    stage = "uploading";
    percent = 0;
    uint8_t length[2]{};
    const bool readLength = readExactly(request, readRequest, reinterpret_cast<char*>(length), sizeof(length));
    const unsigned size = unsigned(length[0]) | unsigned(length[1]) << 8;
    char data[MaxManifest];
    Manifest manifest;
    const bool valid = readLength && size && size <= sizeof(data) && size + 2 < request->content_len &&
        readExactly(request, readRequest, data, size) && verifyManifest(data, size, manifest) &&
        manifest.size + size + 2 == request->content_len;
    const char* result = valid ? writeFirmware(manifest, request, readRequest) : "invalid_signed_manifest";
    busy = false;
    stage = result ? result : "restarting";
    logEvent(result ? LogLevel::Warning : LogLevel::Info, "ota", stage.load());
    if (result) return httpd_resp_send_err(request, HTTPD_400_BAD_REQUEST, result);
    httpd_resp_set_type(request, "application/json");
    const auto response = httpd_resp_sendstr(request, "{\"ok\":true}");
    restartRequested = true;
    return response;
}
}
