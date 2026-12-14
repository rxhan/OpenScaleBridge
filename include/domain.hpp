#pragma once

#include <cstddef>
#include <cstdint>

namespace osb {

constexpr uint32_t ScaleEpoch = 1262304000;
constexpr uint32_t EarliestTime = 1420070400;
constexpr uint8_t MaxUsers = 12;

enum class Origin : uint8_t { Missing, Measured, Scale, Bridge };
struct Value {
    float number = 0;
    Origin origin = Origin::Missing;
};
struct Measurement {
    uint32_t stamp = 0;
    uint32_t unixTime = 0;
    uint16_t centiKg = 0;
    uint8_t scaleUser = 0;
    Value fat, water, muscle, boneKg, bmr, bmi;
};
struct UserMatch {
    uint32_t id = 0;
    uint8_t scaleUser = 0;
    bool enabled = false;
    uint16_t minWeight = 0;
    uint16_t maxWeight = 0;
    uint16_t lastWeight = 0;
};
enum class ExportState : uint8_t {
    Unassigned, Local, Pending, Sending, Sent, Rejected, Uncertain
};

struct BodyFrame {
    uint32_t stamp = 0;
    uint8_t scaleUser = 0;
    Value fat, water, muscle, boneKg, bmr;
};

bool decodeWeight(const uint8_t* bytes, size_t length, Measurement& out);
bool decodeBody(const uint8_t* bytes, size_t length, BodyFrame& out);
bool merge(Measurement& weight, const BodyFrame& body);
uint32_t scaleTime(uint32_t stamp, uint32_t now);
uint32_t assign(const Measurement& measurement, const UserMatch* users, size_t count);
ExportState classifyHttp(int status, bool requestAttempted);
uint32_t retryDelay(unsigned failures, uint32_t retryAfter);
bool validMac(const char* value);
bool validHostname(const char* value);
bool validToken(const char* value);
}
