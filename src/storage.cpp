#include "storage.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>
#include <strings.h>
#include <nvs_flash.h>

namespace osb {
namespace {
void recordKey(char (&key)[16], unsigned index) {
    std::snprintf(key, sizeof(key), "item%03u", index);
}
void cutoffKey(char (&key)[16], const char* mac, unsigned user) {
    unsigned index = 0;
    key[index++] = 'w';
    for (unsigned i = 0; i < 17; ++i) {
        if (mac[i] != ':') key[index++] = mac[i];
    }
    key[index++] = char('0' + user);
    key[index] = '\0';
}

bool save(nvs_handle_t handle, const char* key, const void* value, size_t size) {
    return nvs_set_blob(handle, key, value, size) == ESP_OK && nvs_commit(handle) == ESP_OK;
}
}

bool Storage::begin() {
    if (nvs_open("osb", NVS_READWRITE, &configStore_) != ESP_OK ||
        nvs_flash_init_partition("records") != ESP_OK ||
        nvs_open_from_partition("records", "queue", NVS_READWRITE, &recordsStore_) != ESP_OK) {
        return false;
    }

    uint8_t resetting = 0;
    const auto resetStatus = nvs_get_u8(configStore_, "reset", &resetting);
    if (resetStatus != ESP_OK && resetStatus != ESP_ERR_NVS_NOT_FOUND) return false;
    if (resetting) return erase();

    Settings stored{};
    size_t size = sizeof(stored);
    const auto configStatus = nvs_get_blob(configStore_, "config", &stored, &size);
    if (configStatus == ESP_OK && size == sizeof(stored) && stored.schema == 1) {
        settings = stored;
    } else if (configStatus != ESP_ERR_NVS_NOT_FOUND) {
        return false;
    }

    for (uint16_t i = 0; i < RecordCapacity; ++i) {
        char key[16];
        recordKey(key, i);
        Record record{};
        size = sizeof(record);
        const auto status = nvs_get_blob(recordsStore_, key, &record, &size);
        if (status == ESP_ERR_NVS_NOT_FOUND) continue;
        occupied[i] = true;
        ++used;
        if (status != ESP_OK || size != sizeof(record) || record.schema != 1 ||
            record.state > ExportState::Uncertain || record.mac[17] != '\0') {
            ++damaged;
            records[i].schema = 0;
            continue;
        }
        // A reboot may have occurred after RUNALYZE accepted the request.
        if (record.state == ExportState::Sending) record.state = ExportState::Uncertain;
        records[i] = record;
    }
    return true;
}

bool Storage::saveSettings(const Settings& candidate) {
    if (!save(configStore_, "config", &candidate, sizeof(candidate))) return false;
    settings = candidate;
    return true;
}

bool Storage::write(uint16_t index, const Record& candidate) {
    if (index >= RecordCapacity) return false;
    char key[16];
    recordKey(key, index);
    if (!save(recordsStore_, key, &candidate, sizeof(candidate))) return false;
    records[index] = candidate;
    if (!occupied[index]) {
        occupied[index] = true;
        ++used;
    }
    return true;
}

const Profile* Storage::profile(uint32_t id) const {
    if (!id) return nullptr;
    for (const auto& user : settings.users) {
        if (user.match.id == id) return &user;
    }
    return nullptr;
}

bool Storage::assignRecord(Record& record, uint32_t id) const {
    if (record.state == ExportState::Sending || record.state == ExportState::Sent) return false;
    const auto* user = profile(id);
    if (id && (!user || !user->match.enabled)) return false;
    record.owner = id;
    record.state = ExportState::Local;
    record.destinationRevision = 0;
    record.attempts = 0;
    record.retryAt = 0;
    record.httpStatus = 0;
    record.measurement.bmi = {};
    if (user && user->heightCm) {
        const float meters = user->heightCm / 100.0f;
        record.measurement.bmi = {record.measurement.centiKg / 100.0f / (meters * meters), Origin::Bridge};
    }
    if (user && user->exportEnabled && user->token[0] && record.measurement.unixTime) {
        record.state = ExportState::Pending;
        record.destinationRevision = user->destinationRevision;
    }
    return true;
}

StoreResult Storage::add(const char* mac, const Measurement& measurement) {
    if (!validMac(mac) || measurement.scaleUser > 8) return StoreResult::Error;
    uint16_t freeSlot = RecordCapacity;
    uint16_t oldestTerminal = RecordCapacity;
    for (uint16_t i = 0; i < RecordCapacity; ++i) {
        if (!occupied[i]) {
            if (freeSlot == RecordCapacity) freeSlot = i;
            continue;
        }
        const auto& prior = records[i];
        if (prior.schema != 1) continue;
        if (prior.measurement.stamp == measurement.stamp && prior.measurement.scaleUser == measurement.scaleUser &&
            prior.measurement.centiKg == measurement.centiKg && strcasecmp(prior.mac, mac) == 0) {
            return StoreResult::Duplicate;
        }
        if (prior.measurement.unixTime && (prior.state == ExportState::Sent || prior.state == ExportState::Local) &&
            (oldestTerminal == RecordCapacity || prior.measurement.unixTime <
                                                records[oldestTerminal].measurement.unixTime)) {
            oldestTerminal = i;
        }
    }
    char cutoff[16];
    cutoffKey(cutoff, mac, measurement.scaleUser);
    uint32_t minimum = 0;
    auto cutoffStatus = nvs_get_u32(recordsStore_, cutoff, &minimum);
    if (cutoffStatus != ESP_OK && cutoffStatus != ESP_ERR_NVS_NOT_FOUND) return StoreResult::Error;
    if (minimum && measurement.unixTime && measurement.unixTime <= minimum) return StoreResult::Duplicate;

    if (freeSlot == RecordCapacity || used >= settings.queueLimit) {
        if (oldestTerminal == RecordCapacity) return StoreResult::Full;
        const auto& retired = records[oldestTerminal];
        if (!measurement.unixTime || measurement.unixTime < retired.measurement.unixTime) return StoreResult::Full;
        cutoffKey(cutoff, retired.mac, retired.measurement.scaleUser);
        minimum = 0;
        cutoffStatus = nvs_get_u32(recordsStore_, cutoff, &minimum);
        if (cutoffStatus != ESP_OK && cutoffStatus != ESP_ERR_NVS_NOT_FOUND) return StoreResult::Error;
        if (retired.measurement.unixTime > minimum &&
            (nvs_set_u32(recordsStore_, cutoff, retired.measurement.unixTime) != ESP_OK ||
             nvs_commit(recordsStore_) != ESP_OK)) return StoreResult::Error;
        freeSlot = oldestTerminal;
    }
    Record record{};
    record.measurement = measurement;
    std::snprintf(record.mac, sizeof(record.mac), "%s", mac);
    UserMatch users[MaxUsers];
    for (size_t i = 0; i < MaxUsers; ++i) {
        users[i] = settings.users[i].match;
        if (!users[i].id || !measurement.unixTime) continue;
        uint32_t latest = 0;
        for (uint16_t j = 0; j < RecordCapacity; ++j) {
            const auto& prior = records[j];
            if (occupied[j] && prior.schema == 1 && prior.owner == users[i].id &&
                prior.measurement.unixTime > latest && prior.measurement.unixTime <= measurement.unixTime) {
                users[i].lastWeight = prior.measurement.centiKg;
                latest = prior.measurement.unixTime;
            }
        }
    }
    // P0 is the explicit non-exporting scale guest.
    if (measurement.scaleUser == 0) {
        record.state = ExportState::Local;
    } else {
        const auto id = assign(measurement, users, MaxUsers);
        if (id) assignRecord(record, id);
    }
    return write(freeSlot, record) ? StoreResult::Saved : StoreResult::Error;
}

bool Storage::erase() {
    if (nvs_set_u8(configStore_, "reset", 1) != ESP_OK || nvs_commit(configStore_) != ESP_OK ||
        nvs_erase_all(recordsStore_) != ESP_OK || nvs_commit(recordsStore_) != ESP_OK) return false;
    const auto dropped = nvs_erase_key(configStore_, "config");
    if ((dropped != ESP_OK && dropped != ESP_ERR_NVS_NOT_FOUND) || nvs_commit(configStore_) != ESP_OK ||
        nvs_erase_key(configStore_, "reset") != ESP_OK || nvs_commit(configStore_) != ESP_OK) return false;
    settings = Settings{};
    std::memset(occupied, 0, sizeof(occupied));
    used = damaged = 0;
    return true;
}
}
