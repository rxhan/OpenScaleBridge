#pragma once

#include "storage.hpp"

#include <Arduino.h>
#include <atomic>

namespace osb {
extern Storage store;
extern SemaphoreHandle_t stateLock;
extern SemaphoreHandle_t tlsLock;
extern std::atomic<bool> networkChanged;
extern std::atomic<bool> restartRequested;
extern std::atomic<int> apiPingStatus;
extern std::atomic<int> lastExportStatus;
extern std::atomic<const char*> captureStatus;

class StateGuard {
public:
    StateGuard() { xSemaphoreTake(stateLock, portMAX_DELAY); }
    ~StateGuard() { xSemaphoreGive(stateLock); }
    StateGuard(const StateGuard&) = delete;
    StateGuard& operator=(const StateGuard&) = delete;
};
bool startWeb();
bool schedulePing(uint32_t user);
uint32_t currentTime();
bool setAdminPassword(Settings& settings, const char* password);
bool verifyAdmin(const Settings& settings, const char* password);
}
