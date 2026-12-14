#include "domain.hpp"

#include <algorithm>
#include <cstdlib>
#include <cstring>

namespace osb {
namespace {
uint16_t le16(const uint8_t* bytes) {
    return uint16_t(bytes[0]) | uint16_t(bytes[1]) << 8;
}
uint32_t le32(const uint8_t* bytes) {
    return uint32_t(le16(bytes)) | uint32_t(le16(bytes + 2)) << 16;
}
Value scaleMetric(uint16_t raw, unsigned maximum, float divisor) {
    const auto value = raw & 0x0fffU;
    if (value == 0 || value > maximum) return {};
    return {value / divisor, Origin::Scale};
}
bool lowerOrDigit(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9');
}
}

bool decodeWeight(const uint8_t* bytes, size_t length, Measurement& out) {
    if (!bytes || length < 14 || bytes[0] != 0x1d || bytes[13] > 8) return false;
    const auto weight = le16(bytes + 1);
    if (weight < 500 || weight > 18000) return false;
    out = {};
    out.stamp = le32(bytes + 5);
    out.centiKg = weight;
    out.scaleUser = bytes[13];
    return true;
}

bool decodeBody(const uint8_t* bytes, size_t length, BodyFrame& out) {
    if (!bytes || length < 16 || bytes[0] != 0x6f || bytes[5] > 8) return false;
    out = {le32(bytes + 1), bytes[5],
           scaleMetric(le16(bytes + 8), 1000, 10),
           scaleMetric(le16(bytes + 10), 1000, 10),
           scaleMetric(le16(bytes + 12), 1000, 10),
           scaleMetric(le16(bytes + 14), 200, 10),
           scaleMetric(le16(bytes + 6), 4095, 1)};
    return true;
}

bool merge(Measurement& weight, const BodyFrame& body) {
    if (weight.stamp != body.stamp || weight.scaleUser != body.scaleUser) return false;
    weight.fat = body.fat;
    weight.water = body.water;
    weight.muscle = body.muscle;
    if (body.boneKg.number < weight.centiKg / 100.0f) weight.boneKg = body.boneKg;
    weight.bmr = body.bmr;
    return true;
}

uint32_t scaleTime(uint32_t stamp, uint32_t now) {
    if (now < EarliestTime) return 0;
    const uint64_t latest = uint64_t(now) + 60;
    if (stamp >= EarliestTime && stamp <= latest) return stamp;
    const uint64_t adjusted = uint64_t(stamp) + ScaleEpoch;
    if (adjusted >= EarliestTime && adjusted <= latest) return uint32_t(adjusted);
    return 0;
}

uint32_t assign(const Measurement& measurement, const UserMatch* users, size_t count) {
    uint32_t exact = 0;
    if (measurement.scaleUser != 0) {
        for (size_t i = 0; i < count; ++i) {
            const auto& user = users[i];
            if (user.scaleUser != measurement.scaleUser) continue;
            if (exact != 0 || !user.enabled) return 0;
            exact = user.id;
        }
    }
    if (exact != 0) return exact;

    const UserMatch* candidate = nullptr;
    unsigned matches = 0;
    int best = 32767;
    int next = 32767;
    bool allHaveReference = true;
    for (size_t i = 0; i < count; ++i) {
        const auto& user = users[i];
        if (!user.enabled || (measurement.scaleUser && user.scaleUser) ||
            !user.minWeight || measurement.centiKg < user.minWeight ||
            measurement.centiKg > user.maxWeight) continue;
        ++matches;
        if (matches == 1) candidate = &user;
        allHaveReference = allHaveReference && user.lastWeight != 0;
        const int distance = std::abs(int(measurement.centiKg) - int(user.lastWeight));
        if (distance < best) {
            next = best;
            best = distance;
            candidate = &user;
        } else {
            next = std::min(next, distance);
        }
    }
    if (candidate && (matches == 1 || (allHaveReference && best <= 100 && next - best >= 100))) {
        return candidate->id;
    }
    return 0;
}

ExportState classifyHttp(int status, bool requestAttempted) {
    if (!requestAttempted) return ExportState::Pending;
    if (status <= 0 || status == 408) return ExportState::Uncertain;
    if (status == 200 || status == 201 || status == 204) return ExportState::Sent;
    if (status == 429 || (status >= 500 && status <= 599)) return ExportState::Pending;
    return ExportState::Rejected;
}

uint32_t retryDelay(unsigned failures, uint32_t retryAfter) {
    const uint32_t backoff = std::min(3600U, 15U << std::min(failures, 8U));
    return std::max(backoff, retryAfter);
}

bool validMac(const char* value) {
    if (!value || std::strlen(value) != 17) return false;
    for (unsigned i = 0; i < 17; ++i) {
        const char c = value[i];
        if (i % 3 == 2 ? c != ':' : !((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) {
            return false;
        }
    }
    return true;
}

bool validHostname(const char* value) {
    if (!value) return false;
    const auto size = std::strlen(value);
    if (!size || size > 32 || !lowerOrDigit(value[0]) || !lowerOrDigit(value[size - 1])) return false;
    for (size_t i = 1; i + 1 < size; ++i) {
        if (!lowerOrDigit(value[i]) && value[i] != '-') return false;
    }
    return true;
}

bool validToken(const char* value) {
    if (!value) return false;
    const auto size = std::strlen(value);
    if (size > 128) return false;
    for (size_t i = 0; i < size; ++i) {
        if (value[i] < '!' || value[i] > '~') return false;
    }
    return true;
}
}
