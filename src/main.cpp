#include "app.hpp"
#include "diagnostics.hpp"
#include "runalyze.hpp"
#include "scale.hpp"

#include <ESPmDNS.h>
#include <WiFi.h>
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include <mbedtls/md.h>
#include <mbedtls/pkcs5.h>
#include <mbedtls/platform_util.h>

namespace osb {
Storage store;
SemaphoreHandle_t stateLock;
SemaphoreHandle_t tlsLock;
std::atomic<bool> networkChanged{false};
std::atomic<bool> restartRequested{false};
std::atomic<int> apiPingStatus{0};
std::atomic<int> lastExportStatus{0};
std::atomic<const char*> captureStatus{"waiting"};

namespace {
QueueHandle_t pingQueue;
bool ready = false;
bool connected = false;
bool accessPoint = false;
uint32_t connectStarted = 0;
constexpr uint32_t NetworkTimeout = 45000;

bool adminDigest(const Settings& config, const char* password, uint8_t* output) {
    const auto* md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if (!md) return false;
    return mbedtls_pkcs5_pbkdf2_hmac_ext(MBEDTLS_MD_SHA256,
        reinterpret_cast<const unsigned char*>(password), std::strlen(password),
        config.salt, sizeof(config.salt), 30000, 32, output) == 0;
}

void capture(const char* address, const Measurement& reading) {
    StateGuard guard;
    if (std::strcmp(address, store.settings.scale) != 0) return;
    switch (store.add(address, reading)) {
        case StoreResult::Saved: captureStatus = "stored"; break;
        case StoreResult::Duplicate: captureStatus = "duplicate"; break;
        case StoreResult::Full: captureStatus = "queue_full"; break;
        case StoreResult::Error: captureStatus = "storage_error"; break;
    }
    const auto* event = captureStatus.load();
    const auto severity = std::strcmp(event, "stored") == 0 ? LogLevel::Info :
                          std::strcmp(event, "duplicate") == 0 ? LogLevel::Debug : LogLevel::Warning;
    logEvent(severity, "storage", event);
}

void openAccessPoint() {
    char ssid[32];
    std::snprintf(ssid, sizeof(ssid), "OpenScaleBridge-%06lx",
        static_cast<unsigned long>(ESP.getEfuseMac() & 0xffffff));
    WiFi.mode(WIFI_AP_STA);
    StateGuard guard;
    accessPoint = WiFi.softAP(ssid, store.settings.apPassword);
    logEvent(accessPoint ? LogLevel::Info : LogLevel::Warning, "network", accessPoint ? "ap_started" : "ap_failed");
}

void applyNetwork() {
    // Network calls execute on the Arduino loop rather than the HTTP server task.
    static Settings config;
    {
        StateGuard guard;
        config = store.settings;
    }
    MDNS.end();
    WiFi.persistent(false);
    WiFi.disconnect(false, false);
    WiFi.mode(accessPoint ? WIFI_AP_STA : WIFI_STA);
    WiFi.setHostname(config.hostname);
    IPAddress ip, gateway, subnet, dns;
    if (config.ip[0]) {
        ip.fromString(config.ip);
        gateway.fromString(config.gateway);
        subnet.fromString(config.subnet);
        dns.fromString(config.dns);
        WiFi.config(ip, gateway, subnet, dns);
    } else {
        WiFi.config(IPAddress(), IPAddress(), IPAddress());
    }
    connected = false;
    connectStarted = millis();
    if (config.ssid[0]) {
        WiFi.setAutoReconnect(true);
        WiFi.begin(config.ssid, config.wifiPassword);
    } else if (!accessPoint) {
        openAccessPoint();
    }
}

void serviceNetwork() {
    if (networkChanged.exchange(false)) applyNetwork();
    if (WiFi.status() == WL_CONNECTED) {
        if (connected) return;
        StateGuard guard;
        configTzTime(store.settings.timezone, store.settings.ntp);
        if (MDNS.begin(store.settings.hostname)) MDNS.addService("http", "tcp", 80);
        if (accessPoint) {
            WiFi.softAPdisconnect(true);
            accessPoint = false;
        }
        connected = true;
        logEvent(LogLevel::Info, "network", "connected");
        return;
    }
    if (connected) {
        logEvent(LogLevel::Warning, "network", "disconnected");
        connected = false;
        connectStarted = millis();
    }
    if (!accessPoint && millis() - connectStarted >= NetworkTimeout) openAccessPoint();
}

void exportOne() {
    if (WiFi.status() != WL_CONNECTED || !currentTime()) return;
    const uint32_t now = currentTime();
    static uint32_t globalRetryAt = 0;
    if (now < globalRetryAt) return;

    uint32_t pingUser = 0;
    if (xQueueReceive(pingQueue, &pingUser, 0) == pdTRUE) {
        Profile profile;
        {
            StateGuard guard;
            const auto* user = store.profile(pingUser);
            if (user) profile = *user;
        }
        const int code = runalyzeRequest(profile.token, nullptr).status;
        logEvent(code == 200 ? LogLevel::Info : LogLevel::Warning, "runalyze", "ping_result", code);
        mbedtls_platform_zeroize(profile.token, sizeof(profile.token));
        apiPingStatus = code > 0 ? code : -1;
        return;
    }

    char payload[256];
    char token[129]{};
    uint16_t slot = RecordCapacity;
    {
        StateGuard guard;
        for (uint16_t i = 0; i < RecordCapacity; ++i) {
            const auto& prior = store.records[i];
            if (store.occupied[i] && prior.schema == 1 && prior.state == ExportState::Pending &&
                prior.httpStatus == 429 && prior.retryAt > now) return;
        }
        for (uint16_t i = 0; i < RecordCapacity; ++i) {
            if (!store.occupied[i]) continue;
            auto record = store.records[i];
            if (record.schema != 1 || record.state != ExportState::Pending || record.retryAt > now) continue;
            const auto* user = store.profile(record.owner);
            if (!user || !user->match.enabled || !user->exportEnabled ||
                user->destinationRevision != record.destinationRevision || !user->token[0]) continue;
            if (!runalyzePayload(record.measurement, user->metrics, payload, sizeof(payload))) continue;
            record.state = ExportState::Sending;
            if (!store.write(i, record)) {
                captureStatus = "storage_error";
                return;
            }
            std::memcpy(token, user->token, sizeof(token));
            slot = i;
            break;
        }
    }
    if (slot == RecordCapacity) return;

    const auto result = runalyzeRequest(token, payload);
    mbedtls_platform_zeroize(token, sizeof(token));
    mbedtls_platform_zeroize(payload, sizeof(payload));
    lastExportStatus = result.status > 0 ? result.status : -1;
    StateGuard guard;
    auto record = store.records[slot];
    if (record.state != ExportState::Sending) return;
    record.state = classifyHttp(result.status, result.attempted);
    record.httpStatus = int16_t(result.status);
    logEvent(record.state == ExportState::Sent ? LogLevel::Info : LogLevel::Warning,
        "runalyze", "export_result", result.status);
    if (record.attempts < UINT8_MAX) ++record.attempts;
    if (record.state == ExportState::Sent) record.exportedAt = currentTime();
    if (record.state == ExportState::Pending) {
        record.retryAt = now + retryDelay(record.attempts - 1, result.retryAfter);
        globalRetryAt = record.retryAt;
    }
    if (result.status == 401 || result.status == 403) globalRetryAt = now + 60;
    if (!store.write(slot, record)) {
        store.records[slot].state = ExportState::Uncertain;
        captureStatus = "storage_error";
    }
}

void exportWorker(void*) {
    for (;;) {
        if (xSemaphoreTake(tlsLock, pdMS_TO_TICKS(50)) == pdTRUE) {
            exportOne();
            xSemaphoreGive(tlsLock);
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

struct ProvisioningInput {
    char line[132]{};
    size_t length = 0;
    bool invalid = false;
};

bool readProvisioning(Stream& port, ProvisioningInput& input) {
    auto& line = input.line;
    auto& length = input.length;
    auto& invalid = input.invalid;
    while (port.available()) {
        const auto c = port.read();
        if (c != '\n' && c != '\r') {
            if (length + 1 < sizeof(line)) line[length++] = char(c);
            else invalid = true;
            continue;
        }
        if (!length) continue;
        auto* separator = std::strchr(line, ' ');
        const bool syntax = !invalid && separator && !std::strchr(separator + 1, ' ');
        bool saved = false;
        if (syntax) {
            *separator++ = '\0';
            static Settings candidate;
            candidate = store.settings;
            const auto apLength = std::strlen(line);
            if (apLength >= 16 && apLength < sizeof(candidate.apPassword) &&
                validToken(line) && setAdminPassword(candidate, separator) &&
                std::strcmp(line, separator) != 0) {
                std::memcpy(candidate.apPassword, line, apLength + 1);
                candidate.provisioned = true;
                saved = store.saveSettings(candidate);
            }
            candidate = Settings{};
        }
        mbedtls_platform_zeroize(line, sizeof(line));
        length = 0;
        invalid = false;
        if (saved) return true;
        port.println("Setup input rejected or storage unavailable");
    }
    return false;
}

bool provisioningReady() {
    static ProvisioningInput primary;
    if (readProvisioning(Serial, primary)) return true;
#if ARDUINO_USB_CDC_ON_BOOT
    static ProvisioningInput uart;
    return readProvisioning(Serial0, uart);
#else
    return false;
#endif
}

void serialNotice(const char* message) {
    Serial.println(message);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial0.println(message);
#endif
}

void reportBootHealth(bool healthy) {
#if CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE
    const auto* partition = esp_ota_get_running_partition();
    esp_ota_img_states_t state;
    if (partition && esp_ota_get_state_partition(partition, &state) == ESP_OK && state == ESP_OTA_IMG_PENDING_VERIFY) {
        if (healthy) esp_ota_mark_app_valid_cancel_rollback();
        else esp_ota_mark_app_invalid_rollback_and_reboot();
    }
#else
    (void)healthy;
#endif
}

void startServices() {
    setLogLevel(LogLevel(store.settings.logLevel));
    openAccessPoint();
    applyNetwork();
    startScaleWorker(&capture);
    configureScale(store.settings.scale, store.settings.history);
    pingQueue = xQueueCreate(1, sizeof(uint32_t));
    const bool exporterReady = pingQueue && xTaskCreate(exportWorker, "export", 8192, nullptr, 1, nullptr) == pdPASS;
    if (!exporterReady) lastExportStatus = -2;
    const bool webReady = startWeb();
    if (!webReady) serialNotice("HTTP server unavailable");
    reportBootHealth(exporterReady && webReady);
}
}

uint32_t currentTime() {
    const time_t now = std::time(nullptr);
    return now >= EarliestTime && now <= UINT32_MAX ? uint32_t(now) : 0;
}

bool setAdminPassword(Settings& settings, const char* password) {
    if (!validToken(password) || std::strlen(password) < 16 || std::strlen(password) > 63) return false;
    esp_fill_random(settings.salt, sizeof(settings.salt));
    return adminDigest(settings, password, settings.adminHash);
}

bool verifyAdmin(const Settings& settings, const char* password) {
    uint8_t digest[32]{};
    if (!settings.provisioned || !adminDigest(settings, password, digest)) return false;
    uint8_t difference = 0;
    for (size_t i = 0; i < sizeof(digest); ++i) difference |= digest[i] ^ settings.adminHash[i];
    mbedtls_platform_zeroize(digest, sizeof(digest));
    return difference == 0;
}

bool schedulePing(uint32_t user) {
    if (!pingQueue || lastExportStatus == -2 || WiFi.status() != WL_CONNECTED || !currentTime()) return false;
    apiPingStatus = -2;
    return xQueueOverwrite(pingQueue, &user) == pdTRUE;
}
}

void setup() {
    using namespace osb;
    Serial.begin(115200);
#if ARDUINO_USB_CDC_ON_BOOT
    Serial0.begin(115200);
#endif
    stateLock = xSemaphoreCreateMutex();
    tlsLock = xSemaphoreCreateMutex();
    ready = stateLock && tlsLock && store.begin();
    if (!ready) {
        serialNotice("Storage unavailable. Existing state retained");
        reportBootHealth(false);
        return;
    }
    if (store.settings.provisioned) {
        startServices();
    } else {
        serialNotice("Setup: send distinct AP and admin passphrases separated by a space, then newline");
    }
}

void loop() {
    using namespace osb;
    if (!ready) {
        delay(1000);
        return;
    }
    if (restartRequested.exchange(false)) {
        delay(500);
        ESP.restart();
    }
    static bool servicesStarted = store.settings.provisioned;
    if (!servicesStarted && provisioningReady()) {
        startServices();
        servicesStarted = true;
    }
    if (servicesStarted) serviceNetwork();
    delay(50);
}
