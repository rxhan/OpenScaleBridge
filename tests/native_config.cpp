#include "web_config.hpp"

#include <cassert>
#include <cstring>

using namespace osb;

uint32_t esp_random() { return 73; }

int main() {
    Settings settings;
    std::strcpy(settings.apPassword, "fixture-setup-password");
    std::strcpy(settings.wifiPassword, "fixture-wifi-password");
    std::strcpy(settings.ssid, "fixture-network");

    JsonDocument input;
    assert(!deserializeJson(input, R"({"history":true,"queue_limit":40})"));
    assert(updateConfig(input.as<JsonObjectConst>(), settings));
    assert(settings.history && settings.queueLimit == 40);
    assert(std::strcmp(settings.wifiPassword, "fixture-wifi-password") == 0);

    auto invalid = settings;
    assert(!deserializeJson(input, R"({"queue_limit":null})"));
    assert(!updateConfig(input.as<JsonObjectConst>(), invalid));
    assert(!deserializeJson(input, R"({"schema":2})"));
    assert(!updateConfig(input.as<JsonObjectConst>(), invalid));

    assert(!deserializeJson(input, R"({"ssid":"another-network"})"));
    assert(updateConfig(input.as<JsonObjectConst>(), settings));
    assert(settings.wifiPassword[0] == '\0');

    assert(!deserializeJson(input, R"({"ip":"192.0.2.1","gateway":"192.0.2.254","subnet":"255.255.255.0","dns":"192.0.2.254"})"));
    assert(updateConfig(input.as<JsonObjectConst>(), settings));
    assert(!deserializeJson(input, R"({"ip":"999.0.0.1"})"));
    assert(!updateConfig(input.as<JsonObjectConst>(), invalid));

    Profile user;
    assert(!deserializeJson(input, R"({"name":"Fixture","export":true,"token":"fixture-api-token","height_cm":172})"));
    assert(updateProfile(input.as<JsonObjectConst>(), user));
    assert(user.exportEnabled && user.destinationRevision == 73);
    assert(!deserializeJson(input, R"({"scale_user":9})"));
    assert(!updateProfile(input.as<JsonObjectConst>(), user));
    assert(!deserializeJson(input, R"({"min_centi_kg":9000,"max_centi_kg":6500})"));
    Profile other = user;
    assert(!updateProfile(input.as<JsonObjectConst>(), other));
    assert(!deserializeJson(input, R"({"token":"invalid\u0000tail"})"));
    assert(!updateProfile(input.as<JsonObjectConst>(), other));

    JsonDocument publicData;
    publicConfig(publicData["settings"].to<JsonObject>(), settings);
    publicProfile(publicData["profile"].to<JsonObject>(), user);
    const auto config = publicData["settings"].as<JsonObjectConst>();
    const auto profile = publicData["profile"].as<JsonObjectConst>();
    assert(config["ap_password"].isUnbound());
    assert(config["wifi_password"].isUnbound());
    assert(profile["token"].isUnbound());
    assert(profile["has_token"] == true);
}
