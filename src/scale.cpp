#include "scale.hpp"
#include "diagnostics.hpp"

#include <Arduino.h>
#include <NimBLEDevice.h>
#include <atomic>
#include <cstring>
#include <cstdio>
#include <ctime>
#include <strings.h>
#include <freertos/queue.h>

namespace osb {
namespace {
const NimBLEUUID Service(uint16_t(0x78b2));
const NimBLEUUID Weight(uint16_t(0x8a21));
const NimBLEUUID Body(uint16_t(0x8a22));
const NimBLEUUID Command(uint16_t(0x8a81));
constexpr unsigned DeviceCapacity = 12;
constexpr unsigned SessionCapacity = 40;

struct Frame {
    bool weight;
    uint8_t length;
    uint8_t data[20];
};
struct SessionRecord {
    bool hasWeight = false;
    bool hasBody = false;
    Measurement weight;
    BodyFrame body;
};

DiscoveredScale devices[DeviceCapacity];
unsigned deviceCount = 0;
char configuredMac[18]{};
bool readHistory = false;
SemaphoreHandle_t lock;
QueueHandle_t frames;
RecordSink sink;
std::atomic<bool> enabled{true};
std::atomic<bool> overflow{false};
std::atomic<const char*> status{"initializing"};
std::atomic<uint32_t> lastConnect{0};
NimBLEAddress target;
bool targetAvailable = false;

class ScanCallbacks : public NimBLEScanCallbacks {
    void onResult(const NimBLEAdvertisedDevice* device) override {
        const auto address = device->getAddress();
        const auto mac = address.toString();
        const auto name = device->getName();
        const bool candidate = device->isAdvertisingService(Service) ||
            name.rfind("013197", 0) == 0 || name.rfind("013198", 0) == 0 ||
            name.rfind("0202b6", 0) == 0 || name.rfind("0203b", 0) == 0;
        xSemaphoreTake(lock, portMAX_DELAY);
        const bool selected = strcasecmp(mac.c_str(), configuredMac) == 0;
        if (candidate || selected) {
            unsigned i = 0;
            while (i < deviceCount && mac != devices[i].address) ++i;
            if (i == deviceCount && i < DeviceCapacity) ++deviceCount;
            if (i < DeviceCapacity) {
                std::snprintf(devices[i].address, sizeof(devices[i].address), "%s", mac.c_str());
                std::snprintf(devices[i].name, sizeof(devices[i].name), "%s", name.c_str());
                devices[i].rssi = device->getRSSI();
            }
        }
        const auto previous = lastConnect.load();
        const bool connect = selected && enabled && device->isConnectable() &&
            (!previous || millis() - previous >= 12000);
        if (connect) {
            target = address;
            targetAvailable = true;
        }
        xSemaphoreGive(lock);
        if (connect) NimBLEDevice::getScan()->stop();
    }
} callbacks;

void receiveFrame(NimBLERemoteCharacteristic* characteristic, uint8_t* data, size_t length, bool) {
    if (length > sizeof(Frame::data)) return;
    Frame frame{};
    frame.weight = characteristic->getUUID() == Weight;
    frame.length = uint8_t(length);
    std::memcpy(frame.data, data, length);
    if (xQueueSend(frames, &frame, 0) != pdTRUE) overflow = true;
}

void collect(SessionRecord* session, const Frame& frame, SessionRecord*& lastWeight) {
    Measurement weight;
    BodyFrame body;
    if (frame.weight ? !decodeWeight(frame.data, frame.length, weight)
                     : !decodeBody(frame.data, frame.length, body)) return;
    const auto stamp = frame.weight ? weight.stamp : body.stamp;
    const auto user = frame.weight ? weight.scaleUser : body.scaleUser;
    for (unsigned i = 0; i < SessionCapacity; ++i) {
        auto& item = session[i];
        const bool empty = !item.hasWeight && !item.hasBody;
        if (!empty && (item.hasWeight ? item.weight.stamp : item.body.stamp) != stamp) continue;
        if (!empty && (item.hasWeight ? item.weight.scaleUser : item.body.scaleUser) != user) continue;
        if (frame.weight) {
            item.weight = weight;
            item.hasWeight = true;
            lastWeight = &item;
        } else {
            item.body = body;
            item.hasBody = true;
        }
        return;
    }
    overflow = true;
}

bool readSession(NimBLEClient& client, const NimBLEAddress& address, bool history) {
    xQueueReset(frames);
    overflow = false;
    status = "connecting";
    if (!client.connect(address, true, false, false)) {
        status = "connect_failed";
        return false;
    }
    auto* service = client.getService(Service);
    if (!service) {
        status = "service_missing";
        return false;
    }
    auto* weight = service->getCharacteristic(Weight);
    auto* body = service->getCharacteristic(Body);
    auto* command = service->getCharacteristic(Command);
    if (!weight || !body || !command || !weight->subscribe(false, receiveFrame, true) ||
        !body->subscribe(false, receiveFrame, true)) {
        status = "gatt_error";
        return false;
    }

    const time_t clock = std::time(nullptr);
    const uint32_t now = clock >= EarliestTime && clock <= UINT32_MAX ? uint32_t(clock) : 0;
    if (now) {
        const auto stamp = now - ScaleEpoch;
        const uint8_t sync[] = {2, uint8_t(stamp), uint8_t(stamp >> 8),
                               uint8_t(stamp >> 16), uint8_t(stamp >> 24)};
        if (!command->writeValue(sync, sizeof(sync), command->canWrite())) {
            status = "clock_sync_failed";
            return false;
        }
    }

    status = now ? "receiving" : "waiting_for_time";
    static SessionRecord session[SessionCapacity];
    for (auto& item : session) item = SessionRecord{};
    SessionRecord* lastWeight = nullptr;
    const uint32_t start = millis();
    while (enabled && millis() - start < 10000) {
        Frame frame;
        if (xQueueReceive(frames, &frame, pdMS_TO_TICKS(100)) == pdTRUE) {
            collect(session, frame, lastWeight);
        } else if (!client.isConnected()) {
            break;
        }
    }
    if (overflow) {
        status = "session_full";
        return false;
    }

    auto mac = address.toString();
    for (auto& c : mac) if (c >= 'A' && c <= 'F') c = char(c - 'A' + 'a');
    Measurement* latest = nullptr;
    bool captured = false;
    for (auto& item : session) {
        if (!item.hasWeight) continue;
        auto& reading = item.weight;
        if (item.hasBody) merge(reading, item.body);
        reading.unixTime = scaleTime(reading.stamp, now);
        if (reading.unixTime && (!latest || reading.unixTime >= latest->unixTime)) latest = &reading;
        if (history && (reading.unixTime || !now)) {
            sink(mac.c_str(), reading);
            captured = true;
        }
    }
    if (!history && latest && uint64_t(latest->unixTime) + 60 >= now) {
        sink(mac.c_str(), *latest);
        captured = true;
    } else if (!history && !now && lastWeight) {
        sink(mac.c_str(), lastWeight->weight);
        captured = true;
    }
    status = captured ? "received" : "no_current_record";
    return captured;
}

void worker(void*) {
    NimBLEDevice::init("OpenScaleBridge");
    auto* scanner = NimBLEDevice::getScan();
    auto* client = NimBLEDevice::createClient();
    if (!client) {
        status = "unavailable";
        vTaskDelete(nullptr);
        return;
    }
    client->setConnectTimeout(2500);
    scanner->setScanCallbacks(&callbacks, true);
    scanner->setMaxResults(0);
    scanner->setInterval(160);
    scanner->setWindow(80);
    for (;;) {
        if (enabled) {
            NimBLEAddress address;
            xSemaphoreTake(lock, portMAX_DELAY);
            const bool connect = targetAvailable;
            const bool history = readHistory;
            address = target;
            targetAvailable = false;
            xSemaphoreGive(lock);
            if (connect) {
                scanner->stop();
                const bool success = readSession(*client, address, history);
                logEvent(success ? LogLevel::Info : LogLevel::Warning, "bluetooth", status.load());
                if (client->isConnected()) client->disconnect();
                lastConnect = millis();
            } else {
                if (!scanner->isScanning()) scanner->start(0);
                if (std::strcmp(status.load(), "initializing") == 0 ||
                    std::strcmp(status.load(), "paused") == 0) status = "scanning";
            }
        } else {
            scanner->stop();
            status = "paused";
        }
        vTaskDelay(pdMS_TO_TICKS(100));
    }
}
}

void startScaleWorker(RecordSink recordSink) {
    sink = recordSink;
    lock = xSemaphoreCreateMutex();
    frames = xQueueCreate(32, sizeof(Frame));
    if (!lock || !frames || xTaskCreate(worker, "scale", 6144, nullptr, 2, nullptr) != pdPASS) {
        status = "unavailable";
    }
}

void configureScale(const char* mac, bool history) {
    if (!lock) return;
    xSemaphoreTake(lock, portMAX_DELAY);
    std::snprintf(configuredMac, sizeof(configuredMac), "%s", mac);
    readHistory = history;
    targetAvailable = false;
    xSemaphoreGive(lock);
}

void scanEnabled(bool value) { enabled = value; }
const char* scaleStatus() { return status.load(); }

unsigned discoveredScales(DiscoveredScale* output, unsigned capacity) {
    if (!lock) return 0;
    xSemaphoreTake(lock, portMAX_DELAY);
    const unsigned count = deviceCount < capacity ? deviceCount : capacity;
    std::memcpy(output, devices, count * sizeof(*output));
    xSemaphoreGive(lock);
    return count;
}
}
