#pragma once

#include "domain.hpp"

#include <nvs.h>

namespace osb {

constexpr uint16_t RecordCapacity = 256;
constexpr uint8_t AllMetrics = 15;

struct Profile {
    UserMatch match;
    char name[41]{};
    char token[129]{};
    uint32_t destinationRevision = 0;
    bool exportEnabled = false;
    uint8_t metrics = AllMetrics;
    uint8_t heightCm = 0;
};

struct Settings {
    uint32_t schema = 1;
    char ssid[33]{};
    char wifiPassword[65]{};
    char hostname[33] = "openscalebridge";
    char apPassword[64]{};
    char timezone[65] = "CET-1CEST,M3.5.0,M10.5.0/3";
    char ntp[65] = "pool.ntp.org";
    char ip[16]{}, gateway[16]{}, subnet[16]{}, dns[16]{};
    char scale[18]{};
    uint8_t salt[16]{}, adminHash[32]{};
    uint8_t logLevel = 2;
    bool provisioned = false;
    bool history = false;
    uint16_t queueLimit = RecordCapacity;
    Profile users[MaxUsers]{};
};

struct Record {
    uint32_t schema = 1;
    Measurement measurement;
    char mac[18]{};
    uint32_t owner = 0;
    uint32_t destinationRevision = 0;
    uint32_t retryAt = 0;
    uint32_t exportedAt = 0;
    int16_t httpStatus = 0;
    ExportState state = ExportState::Unassigned;
    uint8_t attempts = 0;
};

enum class StoreResult { Saved, Duplicate, Full, Error };

class Storage {
public:
    bool begin();
    bool saveSettings(const Settings& candidate);
    bool write(uint16_t index, const Record& candidate);
    StoreResult add(const char* mac, const Measurement& measurement);
    bool erase();
    const Profile* profile(uint32_t id) const;
    bool assignRecord(Record& record, uint32_t id) const;

    Settings settings;
    Record records[RecordCapacity]{};
    bool occupied[RecordCapacity]{};
    uint16_t used = 0;
    uint16_t damaged = 0;

private:
    nvs_handle_t configStore_ = 0;
    nvs_handle_t recordsStore_ = 0;
};
}
