#include "diagnostics.hpp"

#include <Arduino.h>
#include <atomic>
#include <esp_timer.h>

namespace osb {
namespace {
struct Event {
    uint32_t uptime;
    LogLevel level;
    const char* component;
    const char* event;
    int detail;
};
constexpr unsigned Capacity = 48;
Event events[Capacity]{};
unsigned nextEvent = 0;
unsigned eventCount = 0;
std::atomic<LogLevel> configuredLevel{LogLevel::Info};
portMUX_TYPE eventLock = portMUX_INITIALIZER_UNLOCKED;
}

void setLogLevel(LogLevel level) { configuredLevel = level; }

void logEvent(LogLevel level, const char* component, const char* event, int detail) {
    if (level > configuredLevel.load() || level == LogLevel::Off) return;
    const Event entry{uint32_t(esp_timer_get_time() / 1000000), level, component, event, detail};
    portENTER_CRITICAL(&eventLock);
    events[nextEvent] = entry;
    nextEvent = (nextEvent + 1) % Capacity;
    if (eventCount < Capacity) ++eventCount;
    portEXIT_CRITICAL(&eventLock);
}

void diagnosticEvents(JsonArray destination) {
    Event snapshot[Capacity];
    portENTER_CRITICAL(&eventLock);
    const unsigned count = eventCount;
    for (unsigned i = 0; i < count; ++i) snapshot[i] = events[(nextEvent + Capacity - count + i) % Capacity];
    portEXIT_CRITICAL(&eventLock);
    for (unsigned i = 0; i < count; ++i) {
        const auto& event = snapshot[i];
        auto entry = destination.add<JsonObject>();
        entry["uptime"] = event.uptime;
        entry["level"] = uint8_t(event.level);
        entry["component"] = event.component;
        entry["event"] = event.event;
        if (event.detail) entry["code"] = event.detail;
    }
}
}
