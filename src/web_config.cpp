#include "web_config.hpp"

#include <Arduino.h>
#include <cstring>
#include <esp_random.h>

namespace osb {
namespace {
template <size_t N>
bool readString(JsonObjectConst input, const char* name, char (&target)[N]) {
    const auto value = input[name];
    if (value.isUnbound()) return true;
    if (!value.is<const char*>()) return false;
    const auto text = value.as<JsonString>();
    if (text.size() >= N || std::strlen(text.c_str()) != text.size()) return false;
    for (size_t i = 0; i < text.size(); ++i) {
        const auto c = static_cast<unsigned char>(text.c_str()[i]);
        if (c < 32 || c == 127) return false;
    }
    std::memcpy(target, text.c_str(), text.size() + 1);
    return true;
}

template <typename T>
bool readInteger(JsonObjectConst input, const char* name, T& target, T limit) {
    const auto value = input[name];
    if (value.isUnbound()) return true;
    if (!value.is<T>() || value.as<T>() > limit) return false;
    target = value.as<T>();
    return true;
}

bool readBool(JsonObjectConst input, const char* name, bool& target) {
    const auto value = input[name];
    if (value.isUnbound()) return true;
    if (!value.is<bool>()) return false;
    target = value.as<bool>();
    return true;
}

bool validAddress(const char* text) {
    IPAddress address;
    return address.fromString(text) && address != IPAddress();
}
}

void publicProfile(JsonObject result, const Profile& user) {
    result["id"] = user.match.id;
    result["name"] = user.name;
    result["enabled"] = user.match.enabled;
    result["scale_user"] = user.match.scaleUser;
    result["min_centi_kg"] = user.match.minWeight;
    result["max_centi_kg"] = user.match.maxWeight;
    result["last_centi_kg"] = user.match.lastWeight;
    result["height_cm"] = user.heightCm;
    result["export"] = user.exportEnabled;
    result["metrics"] = user.metrics;
    result["has_token"] = user.token[0] != '\0';
}

void publicConfig(JsonObject result, const Settings& config) {
    result["schema"] = config.schema;
    result["ssid"] = config.ssid;
    result["hostname"] = config.hostname;
    result["ip"] = config.ip;
    result["gateway"] = config.gateway;
    result["subnet"] = config.subnet;
    result["dns"] = config.dns;
    result["timezone"] = config.timezone;
    result["ntp"] = config.ntp;
    result["scale"] = config.scale;
    result["history"] = config.history;
    result["queue_limit"] = config.queueLimit;
    result["log_level"] = config.logLevel;
    result["has_wifi_password"] = config.wifiPassword[0] != '\0';
}

bool updateConfig(JsonObjectConst input, Settings& config) {
    if (input.isNull()) return false;
    const auto schema = input["schema"];
    if (!schema.isUnbound() && (!schema.is<uint32_t>() || schema != config.schema)) return false;
    if (input["ssid"].is<const char*>() &&
        std::strcmp(input["ssid"].as<const char*>(), config.ssid) != 0) config.wifiPassword[0] = 0;
    if (!readString(input, "ssid", config.ssid) ||
        !readString(input, "wifi_password", config.wifiPassword) ||
        !readString(input, "ap_password", config.apPassword) ||
        !readString(input, "hostname", config.hostname) ||
        !readString(input, "ip", config.ip) ||
        !readString(input, "gateway", config.gateway) ||
        !readString(input, "subnet", config.subnet) ||
        !readString(input, "dns", config.dns) ||
        !readString(input, "ntp", config.ntp) ||
        !readString(input, "timezone", config.timezone) ||
        !readString(input, "scale", config.scale) ||
        !readBool(input, "history", config.history) ||
        !readInteger(input, "queue_limit", config.queueLimit, RecordCapacity) ||
        !readInteger(input, "log_level", config.logLevel, uint8_t(3)) ||
        !config.queueLimit || !validHostname(config.hostname) ||
        (config.scale[0] && !validMac(config.scale)) ||
        !config.timezone[0] || !config.ntp[0]) return false;
    for (const char* c = config.ntp; *c; ++c) {
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') ||
              (*c >= '0' && *c <= '9') || *c == '.' || *c == '-')) return false;
    }
    if (config.ip[0] && (!validAddress(config.ip) || !validAddress(config.gateway) ||
                         !validAddress(config.subnet) || !validAddress(config.dns))) return false;
    if (!validToken(config.apPassword) || std::strlen(config.apPassword) < 16) return false;
    const auto length = std::strlen(config.wifiPassword);
    if (length && length < 8) return false;
    if (length == 64 && std::strspn(config.wifiPassword, "0123456789abcdefABCDEF") != 64) return false;
    return true;
}

bool updateProfile(JsonObjectConst input, Profile& user) {
    if (input.isNull()) return false;
    const auto replacement = input["token"];
    const bool tokenChanged = replacement.is<const char*>() &&
        std::strcmp(replacement.as<const char*>(), user.token) != 0;
    if (!readString(input, "name", user.name) ||
        !readString(input, "token", user.token) ||
        !readBool(input, "enabled", user.match.enabled) ||
        !readBool(input, "export", user.exportEnabled) ||
        !readInteger(input, "scale_user", user.match.scaleUser, uint8_t(8)) ||
        !readInteger(input, "min_centi_kg", user.match.minWeight, uint16_t(18000)) ||
        !readInteger(input, "max_centi_kg", user.match.maxWeight, uint16_t(18000)) ||
        !readInteger(input, "last_centi_kg", user.match.lastWeight, uint16_t(18000)) ||
        !readInteger(input, "height_cm", user.heightCm, uint8_t(250)) ||
        !readInteger(input, "metrics", user.metrics, AllMetrics) ||
        !validToken(user.token) || !user.name[0] ||
        (user.heightCm && user.heightCm < 50) ||
        (user.match.minWeight && user.match.minWeight < 500) ||
        (user.match.lastWeight && user.match.lastWeight < 500) ||
        user.match.minWeight > user.match.maxWeight ||
        (!user.match.minWeight && user.match.maxWeight) ||
        (user.exportEnabled && !user.token[0])) return false;
    if (tokenChanged) {
        do user.destinationRevision = esp_random(); while (!user.destinationRevision);
    }
    return true;
}
}
