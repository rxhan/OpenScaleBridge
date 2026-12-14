#pragma once

#include "domain.hpp"

namespace osb {
struct HttpResult {
    int status = 0;
    bool attempted = false;
    uint32_t retryAfter = 0;
};
bool runalyzePayload(const Measurement& reading, uint8_t metrics, char* output, size_t capacity);
HttpResult runalyzeRequest(const char* token, const char* payload);
}
