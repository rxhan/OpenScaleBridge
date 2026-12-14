#include "app.hpp"
#include "diagnostics.hpp"
#include "ota.hpp"
#include "scale.hpp"
#include "web_config.hpp"
#include "web_assets.hpp"

#include <ArduinoJson.h>
#include <WiFi.h>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <esp_ota_ops.h>
#include <esp_random.h>
#include <esp_timer.h>
#include <mbedtls/base64.h>
#include <mbedtls/platform_util.h>

namespace osb {
namespace {
constexpr char Prefix[] = "/api/v1/";
constexpr unsigned PageSize = 20;
constexpr unsigned MaxJson = 4096;
uint32_t blockedUntil = 0;
unsigned failedAuth = 0;

bool header(httpd_req_t* request, const char* key, char* output, size_t capacity) {
    return httpd_req_get_hdr_value_str(request, key, output, capacity) == ESP_OK;
}

void securityHeaders(httpd_req_t* request) {
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(request, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(request, "Referrer-Policy", "no-referrer");
    httpd_resp_set_hdr(request, "Content-Security-Policy",
        "default-src 'none'; script-src 'self'; style-src 'self'; connect-src 'self'; "
        "frame-ancestors 'none'; base-uri 'none'; form-action 'self'");
}

esp_err_t json(httpd_req_t* request, const JsonDocument& doc) {
    String output;
    if (doc.overflowed() || !output.reserve(measureJson(doc) + 1)) {
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "out_of_memory");
    }
    serializeJson(doc, output);
    httpd_resp_set_type(request, "application/json");
    return httpd_resp_send(request, output.c_str(), output.length());
}

esp_err_t error(httpd_req_t* request, const char* status, const char* detail) {
    httpd_resp_set_status(request, status);
    JsonDocument doc;
    doc["error"] = detail;
    return json(request, doc);
}

bool authenticate(httpd_req_t* request) {
    if (blockedUntil && int32_t(blockedUntil - millis()) > 0) {
        error(request, "429 Too Many Requests", "authentication_rate_limited");
        return false;
    }
    char authorization[112]{};
    unsigned char decoded[72]{};
    size_t count = 0;
    bool valid = false;
    if (header(request, "Authorization", authorization, sizeof(authorization)) &&
        std::strncmp(authorization, "Basic ", 6) == 0 &&
        mbedtls_base64_decode(decoded, sizeof(decoded) - 1, &count,
            reinterpret_cast<unsigned char*>(authorization + 6), std::strlen(authorization + 6)) == 0 &&
        count > 6 && std::memcmp(decoded, "admin:", 6) == 0 &&
        std::strlen(reinterpret_cast<char*>(decoded)) == count) {
        // Copy only the credentials needed for authentication. PBKDF2 runs outside the lock.
        static Settings auth;
        {
            StateGuard guard;
            auth.provisioned = store.settings.provisioned;
            std::memcpy(auth.salt, store.settings.salt, sizeof(auth.salt));
            std::memcpy(auth.adminHash, store.settings.adminHash, sizeof(auth.adminHash));
        }
        valid = verifyAdmin(auth, reinterpret_cast<char*>(decoded + 6));
    }
    mbedtls_platform_zeroize(authorization, sizeof(authorization));
    mbedtls_platform_zeroize(decoded, sizeof(decoded));
    if (valid) {
        failedAuth = 0;
        blockedUntil = 0;
        return true;
    }
    if (++failedAuth >= 5) {
        blockedUntil = millis() + 15000;
        failedAuth = 0;
    }
    httpd_resp_set_hdr(request, "WWW-Authenticate", "Basic realm=\"OpenScaleBridge\", charset=\"UTF-8\"");
    error(request, "401 Unauthorized", "authentication_required");
    return false;
}

bool trustedHost(httpd_req_t* request) {
    char host[72]{};
    if (!header(request, "Host", host, sizeof(host))) return false;
    auto* port = std::strchr(host, ':');
    if (port) {
        if (std::strcmp(port, ":80") != 0) return false;
        *port = '\0';
    }
    if (WiFi.status() == WL_CONNECTED && WiFi.localIP().toString() == host) return true;
    if ((WiFi.getMode() & WIFI_MODE_AP) && WiFi.softAPIP().toString() == host) return true;
    StateGuard guard;
    const String name(store.settings.hostname);
    return name == host || name + ".local" == host;
}

bool readJson(httpd_req_t* request, JsonDocument& data) {
    char contentType[50]{};
    if (!header(request, "Content-Type", contentType, sizeof(contentType)) ||
        std::strcmp(contentType, "application/json") != 0 ||
        request->content_len == 0 || request->content_len > MaxJson) return false;
    // The HTTP server handles one request at a time.
    static char buffer[MaxJson];
    size_t offset = 0;
    const uint32_t start = millis();
    while (offset < request->content_len && millis() - start < 6000) {
        const int count = httpd_req_recv(request, buffer + offset, request->content_len - offset);
        if (count <= 0) break;
        offset += size_t(count);
    }
    const bool valid = offset == request->content_len &&
        !deserializeJson(data, static_cast<const char*>(buffer), offset,
                         DeserializationOption::NestingLimit(5)) && data.is<JsonObject>();
    mbedtls_platform_zeroize(buffer, offset);
    return valid;
}

const char* stateName(ExportState state) {
    switch (state) {
        case ExportState::Unassigned: return "unassigned";
        case ExportState::Local: return "local";
        case ExportState::Pending: return "pending";
        case ExportState::Sending: return "sending";
        case ExportState::Sent: return "sent";
        case ExportState::Rejected: return "rejected";
        case ExportState::Uncertain: return "uncertain";
    }
    return "unknown";
}

void metric(JsonObject object, const char* key, Value value) {
    if (value.origin == Origin::Missing) return;
    object[key] = value.number;
}

void measurement(JsonObject object, unsigned slot, const Record& record) {
    const auto& m = record.measurement;
    object["slot"] = slot;
    object["stamp"] = m.stamp;
    object["owner"] = record.owner;
    object["weight_kg"] = m.centiKg / 100.0f;
    object["scale_user"] = m.scaleUser;
    object["time"] = m.unixTime;
    object["state"] = stateName(record.state);
    object["http_status"] = std::max(int16_t(0), record.httpStatus);
    object["device"] = record.mac;
    const auto* user = store.profile(record.owner);
    if (user) object["name"] = user->name;
    if (record.state == ExportState::Pending &&
        (!user || !user->match.enabled || !user->exportEnabled ||
         user->destinationRevision != record.destinationRevision)) object["on_hold"] = true;
    metric(object, "fat_percent", m.fat);
    metric(object, "water_percent", m.water);
    metric(object, "muscle_percent", m.muscle);
    metric(object, "bone_kg", m.boneKg);
    metric(object, "bmr_kcal", m.bmr);
    metric(object, "bmi", m.bmi);
}

void networkStatus(JsonObject out) {
    const bool online = WiFi.status() == WL_CONNECTED;
    out["connected"] = online;
    out["ap"] = bool(WiFi.getMode() & WIFI_MODE_AP);
    out["ip"] = WiFi.localIP().toString();
    out["ap_ip"] = WiFi.softAPIP().toString();
    out["clock_synchronized"] = currentTime() != 0;
    if (online) out["rssi"] = WiFi.RSSI();
}

void exportStatus(JsonObject out) {
    unsigned pending = 0;
    unsigned failed = 0;
    uint32_t last = 0;
    for (unsigned i = 0; i < RecordCapacity; ++i) {
        const auto& record = store.records[i];
        if (!store.occupied[i] || record.schema != 1) continue;
        pending += record.state == ExportState::Pending || record.state == ExportState::Sending;
        failed += record.state == ExportState::Uncertain || record.state == ExportState::Rejected;
        last = std::max(last, record.exportedAt);
    }
    out["pending"] = pending;
    out["failed"] = failed;
    out["last_success"] = last;
    out["last_http_status"] = lastExportStatus.load();
    out["ping_status"] = apiPingStatus.load();
}

void systemInfo(JsonObject out) {
    out["version"] = FirmwareVersion;
    out["commit"] = BuildCommit;
    out["build_time"] = BuildTimestamp;
    out["variant"] = FirmwareVariant;
    out["chip"] = ESP.getChipModel();
    out["flash_bytes"] = ESP.getFlashChipSize();
    out["free_heap"] = ESP.getFreeHeap();
    out["min_free_heap"] = ESP.getMinFreeHeap();
    out["uptime_seconds"] = esp_timer_get_time() / 1000000;
    const auto* running = esp_ota_get_running_partition();
    if (running) out["partition"] = running->label;
    out["nvs_records"] = store.used;
    out["damaged_records"] = store.damaged;
    out["queue_limit"] = store.settings.queueLimit;
}

bool match(const char* path, const char* name) { return std::strcmp(path, name) == 0; }

esp_err_t getApi(httpd_req_t* request, const char* path) {
    JsonDocument out;
    {
        StateGuard guard;
        if (match(path, "status")) {
            networkStatus(out["network"].to<JsonObject>());
            exportStatus(out["exports"].to<JsonObject>());
            systemInfo(out["system"].to<JsonObject>());
            out["ble"] = scaleStatus();
            out["capture"] = captureStatus.load();
            unsigned latest = RecordCapacity;
            for (unsigned i = 0; i < RecordCapacity; ++i) {
                if (!store.occupied[i] || store.records[i].schema != 1) continue;
                if (latest == RecordCapacity || store.records[i].measurement.unixTime >=
                                               store.records[latest].measurement.unixTime) latest = i;
            }
            if (latest < RecordCapacity) measurement(out["latest"].to<JsonObject>(), latest, store.records[latest]);
        } else if (match(path, "system/info")) {
            systemInfo(out.to<JsonObject>());
        } else if (match(path, "network/status")) {
            networkStatus(out.to<JsonObject>());
        } else if (match(path, "network/scan")) {
            const int count = WiFi.scanComplete();
            out["scanning"] = count == WIFI_SCAN_RUNNING;
            auto list = out["items"].to<JsonArray>();
            for (int i = 0; i < std::min(count, 20); ++i) {
                auto ap = list.add<JsonObject>();
                ap["ssid"] = WiFi.SSID(i);
                ap["rssi"] = WiFi.RSSI(i);
            }
        } else if (match(path, "scales") || match(path, "bluetooth/scan")) {
            DiscoveredScale devices[12];
            const unsigned count = discoveredScales(devices, 12);
            out["status"] = scaleStatus();
            out["selected"] = store.settings.scale;
            auto list = out["items"].to<JsonArray>();
            for (unsigned i = 0; i < count; ++i) {
                auto entry = list.add<JsonObject>();
                entry["mac"] = devices[i].address;
                entry["name"] = devices[i].name;
                entry["rssi"] = devices[i].rssi;
                entry["model"] = "Medisana BS 444 candidate";
            }
        } else if (match(path, "config") || match(path, "config/backup")) {
            if (match(path, "config/backup")) {
                httpd_resp_set_hdr(request, "Content-Disposition", "attachment; filename=openscalebridge.json");
            }
            publicConfig(out.to<JsonObject>(), store.settings);
            if (match(path, "config/backup")) {
                auto profiles = out["profiles"].to<JsonArray>();
                for (const auto& user : store.settings.users) {
                    if (!user.match.id) continue;
                    auto profile = profiles.add<JsonObject>();
                    publicProfile(profile, user);
                    profile.remove("id");
                    profile.remove("has_token");
                    profile["export"] = false;
                }
            }
        } else if (match(path, "users")) {
            auto list = out["items"].to<JsonArray>();
            for (const auto& user : store.settings.users) {
                if (user.match.id) publicProfile(list.add<JsonObject>(), user);
            }
        } else if (match(path, "measurements")) {
            char query[80]{};
            char value[20]{};
            unsigned offset = 0;
            uint32_t owner = 0;
            bool filter = false;
            if (httpd_req_get_url_query_str(request, query, sizeof(query)) == ESP_OK) {
                if (httpd_query_key_value(query, "offset", value, sizeof(value)) == ESP_OK) {
                    offset = std::min(unsigned(std::strtoul(value, nullptr, 10)), unsigned(RecordCapacity));
                }
                if (httpd_query_key_value(query, "owner", value, sizeof(value)) == ESP_OK) {
                    owner = std::strtoul(value, nullptr, 10);
                    filter = true;
                }
            }
            auto list = out["items"].to<JsonArray>();
            unsigned i = offset;
            for (; i < RecordCapacity && list.size() < PageSize; ++i) {
                if (!store.occupied[i] || store.records[i].schema != 1 ||
                    (filter && store.records[i].owner != owner)) continue;
                measurement(list.add<JsonObject>(), i, store.records[i]);
            }
            if (i < RecordCapacity) out["next"] = i;
        } else if (match(path, "exports/status")) {
            exportStatus(out.to<JsonObject>());
        } else if (match(path, "ota/status")) {
            otaStatus(out.to<JsonObject>());
        } else if (match(path, "logs")) {
            out["bluetooth"] = scaleStatus();
            out["capture"] = captureStatus.load();
            out["api_status"] = lastExportStatus.load();
            out["storage_errors"] = store.damaged;
            diagnosticEvents(out["events"].to<JsonArray>());
        } else {
            return error(request, "404 Not Found", "route_not_found");
        }
    }
    return json(request, out);
}

const char* updateUser(JsonObjectConst in, bool remove) {
    static Settings candidate;
    candidate = store.settings;
    const auto id = in["id"].as<uint32_t>();
    Profile* selected = nullptr;
    for (auto& user : candidate.users) {
        if (user.match.id == id) { selected = &user; break; }
    }
    if (!selected || (remove && !id)) return "user_not_found_or_capacity";
    if (remove) {
        *selected = Profile{};
    } else {
        if (!id) {
            do selected->match.id = esp_random(); while (!selected->match.id || store.profile(selected->match.id));
        }
        if (!updateProfile(in, *selected)) return "invalid_user";
        for (const auto& user : candidate.users) {
            if (&user != selected && user.match.id && user.match.scaleUser &&
                user.match.scaleUser == selected->match.scaleUser) return "scale_user_already_assigned";
        }
    }
    return store.saveSettings(candidate) ? nullptr : "storage_error";
}

const char* mutate(JsonObjectConst in, const char* path) {
    if (match(path, "config") || match(path, "config/restore") || match(path, "system/admin")) {
        static Settings candidate;
        candidate = store.settings;
        if (match(path, "system/admin")) {
            if (!setAdminPassword(candidate, in["password"] | "")) return "invalid_password";
        } else {
            if (!updateConfig(in, candidate)) return "invalid_configuration";
        }
        if (match(path, "config/restore") && !in["profiles"].isUnbound()) {
            const auto imported = in["profiles"].as<JsonArrayConst>();
            if (imported.isNull() || imported.size() > MaxUsers) return "invalid_profiles";
            for (auto& user : candidate.users) user = Profile{};
            unsigned i = 0;
            for (const auto value : imported) {
                const auto profile = value.as<JsonObjectConst>();
                if (profile.isNull() || !profile["token"].isUnbound() || profile["export"] == true) return "backup_contains_credentials";
                auto& user = candidate.users[i++];
                if (!updateProfile(profile, user)) return "invalid_profile";
                for (unsigned j = 0; j + 1 < i; ++j) {
                    if (user.match.scaleUser && user.match.scaleUser == candidate.users[j].match.scaleUser) {
                        return "scale_user_already_assigned";
                    }
                }
                bool collision;
                do {
                    user.match.id = esp_random();
                    collision = !user.match.id || store.profile(user.match.id);
                    for (unsigned j = 0; j + 1 < i; ++j) {
                        collision = collision || user.match.id == candidate.users[j].match.id;
                    }
                } while (collision);
            }
        }
        const auto& previous = store.settings;
        const bool apChanged = std::strcmp(previous.apPassword, candidate.apPassword) != 0;
        const bool changed = std::strcmp(previous.ssid, candidate.ssid) ||
            std::strcmp(previous.wifiPassword, candidate.wifiPassword) ||
            std::strcmp(previous.hostname, candidate.hostname) || std::strcmp(previous.ip, candidate.ip) ||
            std::strcmp(previous.gateway, candidate.gateway) || std::strcmp(previous.subnet, candidate.subnet) ||
            std::strcmp(previous.dns, candidate.dns) || std::strcmp(previous.ntp, candidate.ntp) ||
            std::strcmp(previous.timezone, candidate.timezone);
        if (!store.saveSettings(candidate)) return "storage_error";
        setLogLevel(LogLevel(candidate.logLevel));
        configureScale(candidate.scale, candidate.history);
        if (apChanged) restartRequested = true;
        else if (changed) networkChanged = true;
        return nullptr;
    }
    if (match(path, "users") || match(path, "users/delete")) return updateUser(in, match(path, "users/delete"));
    if (match(path, "network/scan")) {
        if (WiFi.scanComplete() == WIFI_SCAN_RUNNING) return nullptr;
        return WiFi.scanNetworks(true, true) == WIFI_SCAN_FAILED ? "scan_failed" : nullptr;
    }
    if (match(path, "bluetooth/scan")) {
        if (!in["enabled"].is<bool>()) return "invalid_scan_flag";
        scanEnabled(in["enabled"].as<bool>());
        return nullptr;
    }
    if (match(path, "runalyze/test")) {
        const auto id = in["id"].as<uint32_t>();
        const auto* user = store.profile(id);
        if (!user || !user->token[0]) return "token_required";
        return schedulePing(id) ? nullptr : "network_or_clock_unavailable";
    }
    if (match(path, "measurements/assign") || match(path, "measurements/retry")) {
        if (!in["slot"].is<uint16_t>() || !in["stamp"].is<uint32_t>()) return "invalid_record";
        const unsigned slot = in["slot"].as<unsigned>();
        if (slot >= RecordCapacity || !store.occupied[slot] || store.records[slot].schema != 1) {
            return "invalid_record";
        }
        auto record = store.records[slot];
        if (record.measurement.stamp != in["stamp"].as<uint32_t>()) return "stale_record";
        const bool retry = match(path, "measurements/retry");
        if (!retry && !in["owner"].is<uint32_t>()) return "invalid_owner";
        if (record.state == ExportState::Uncertain && in["confirm_possible_duplicate"] != true) {
            return "confirmation_required";
        }
        if (!record.measurement.unixTime) {
            record.measurement.unixTime = scaleTime(record.measurement.stamp, currentTime());
        }
        if (!store.assignRecord(record, retry ? record.owner : in["owner"].as<uint32_t>())) {
            return "invalid_assignment";
        }
        if (retry && record.state != ExportState::Pending) return "export_disabled_or_time_missing";
        return store.write(slot, record) ? nullptr : "storage_error";
    }
    if (match(path, "system/restart") || match(path, "system/reset")) {
        if (match(path, "system/reset")) {
            if (in["confirm"] != "factory-reset") return "confirmation_required";
            for (unsigned i = 0; i < RecordCapacity; ++i) {
                if (store.occupied[i] && store.records[i].state == ExportState::Sending) return "export_in_progress";
            }
            if (!store.erase()) return "storage_error";
            configureScale("", false);
        }
        restartRequested = true;
        return nullptr;
    }
    if (match(path, "ota/check") || match(path, "ota/install")) {
        return startReleaseOperation(match(path, "ota/install"), in["version"] | "");
    }
    return "route_not_found";
}

esp_err_t api(httpd_req_t* request) {
    securityHeaders(request);
    if (!trustedHost(request)) return error(request, "403 Forbidden", "host_not_allowed");
    const char* raw = request->uri + sizeof(Prefix) - 1;
    const size_t pathLength = std::strcspn(raw, "?");
    char path[40]{};
    if (pathLength >= sizeof(path)) return error(request, "404 Not Found", "route_not_found");
    std::memcpy(path, raw, pathLength);
    char client[24]{};
    if (!header(request, "X-OSB-Client", client, sizeof(client)) || std::strcmp(client, "local-v1")) {
        return error(request, "403 Forbidden", "client_header_required");
    }
    if (!authenticate(request)) return ESP_OK;
    if (request->method == HTTP_GET) return getApi(request, path);
    if (match(path, "ota/upload")) return uploadFirmware(request);
    if (request->content_len > MaxJson) return error(request, "413 Payload Too Large", "request_too_large");
    JsonDocument in;
    if (!readJson(request, in)) return error(request, "400 Bad Request", "invalid_json");
    const char* issue;
    {
        StateGuard guard;
        issue = mutate(in.as<JsonObjectConst>(), path);
    }
    if (issue) {
        const char* code = match(issue, "route_not_found") ? "404 Not Found" :
                           match(issue, "storage_error") ? "507 Insufficient Storage" : "422 Unprocessable Content";
        return error(request, code, issue);
    }
    JsonDocument out;
    out["ok"] = true;
    return json(request, out);
}

esp_err_t asset(httpd_req_t* request) {
    securityHeaders(request);
    if (!trustedHost(request)) return error(request, "403 Forbidden", "host_not_allowed");
    if (!authenticate(request)) return ESP_OK;
    const Asset* content = nullptr;
    if (match(request->uri, "/")) content = &IndexHtml;
    if (match(request->uri, "/app.js")) content = &AppJs;
    if (match(request->uri, "/style.css")) content = &StyleCss;
    if (!content) return error(request, "404 Not Found", "route_not_found");
    httpd_resp_set_type(request, content->type);
    httpd_resp_set_hdr(request, "Content-Encoding", "gzip");
    return httpd_resp_send(request, reinterpret_cast<const char*>(content->data), content->size);
}
}

bool startWeb() {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.stack_size = 10000;
    config.max_open_sockets = 4;
    config.lru_purge_enable = true;
    config.recv_wait_timeout = 4;
    config.send_wait_timeout = 4;
    httpd_handle_t server;
    if (httpd_start(&server, &config) != ESP_OK) return false;
    const httpd_uri_t routes[] = {
        {"/api/v1/*", HTTP_GET, api, nullptr},
        {"/api/v1/*", HTTP_POST, api, nullptr},
        {"/", HTTP_GET, asset, nullptr},
        {"/app.js", HTTP_GET, asset, nullptr},
        {"/style.css", HTTP_GET, asset, nullptr}
    };
    for (const auto& route : routes) {
        if (httpd_register_uri_handler(server, &route) != ESP_OK) {
            httpd_stop(server);
            return false;
        }
    }
    return true;
}
}
