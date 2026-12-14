#pragma once

#include "storage.hpp"
#include <ArduinoJson.h>

namespace osb {
void publicConfig(JsonObject result, const Settings& config);
void publicProfile(JsonObject result, const Profile& user);
bool updateConfig(JsonObjectConst input, Settings& config);
bool updateProfile(JsonObjectConst input, Profile& user);
}
