#include "runalyze.hpp"

#include <cmath>
#include <cstdio>
#include <ctime>

namespace osb {
bool runalyzePayload(const Measurement& reading, uint8_t metrics, char* output, size_t capacity) {
    if (!output || capacity == 0 || reading.unixTime < EarliestTime ||
        reading.centiKg < 500 || reading.centiKg > 18000) return false;
    const time_t timestamp = reading.unixTime;
    std::tm utc{};
    char date[24]{};
    if (!gmtime_r(&timestamp, &utc) || !std::strftime(date, sizeof(date), "%Y-%m-%dT%H:%M:%SZ", &utc)) {
        return false;
    }
    const int prefix = std::snprintf(output, capacity, "{\"date_time\":\"%s\",\"weight\":%u.%02u",
        date, unsigned(reading.centiKg / 100), unsigned(reading.centiKg % 100));
    if (prefix < 0 || size_t(prefix) >= capacity) return false;
    size_t used = size_t(prefix);
    const Value values[] = {reading.fat, reading.water, reading.muscle, reading.boneKg};
    const char* keys[] = {"fat_percentage", "water_percentage", "muscle_percentage", "bone_percentage"};
    for (unsigned i = 0; i < 4; ++i) {
        if (!(metrics & (1U << i)) || values[i].origin == Origin::Missing) continue;
        const float amount = i == 3 ? values[i].number * 10000 / reading.centiKg : values[i].number;
        if (!std::isfinite(amount) || amount <= 0 || amount > 100) continue;
        const auto hundredths = unsigned(std::lround(amount * 100));
        const int length = std::snprintf(output + used, capacity - used, ",\"%s\":%u.%02u",
            keys[i], hundredths / 100, hundredths % 100);
        if (length < 0 || size_t(length) >= capacity - used) return false;
        used += size_t(length);
    }
    if (capacity - used < 2) return false;
    output[used] = '}';
    output[used + 1] = '\0';
    return true;
}
}
