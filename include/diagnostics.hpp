#pragma once

#include <ArduinoJson.h>
#include <cstdint>

namespace osb {
enum class LogLevel : uint8_t { Off, Warning, Info, Debug };
void setLogLevel(LogLevel level);
void logEvent(LogLevel level, const char* component, const char* event, int detail = 0);
void diagnosticEvents(JsonArray destination);
}
