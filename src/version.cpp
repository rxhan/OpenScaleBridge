#include "version.hpp"
#include <cstring>

namespace osb {
bool parseVersion(const char* text, Version& version) {
    if (!text) return false;
    Version parsed;
    uint16_t* fields[] = {&parsed.major, &parsed.minor, &parsed.patch};
    for (unsigned i = 0; i < 3; ++i) {
        if (*text < '0' || *text > '9' || (*text == '0' && text[1] >= '0' && text[1] <= '9')) {
            return false;
        }
        unsigned value = 0;
        while (*text >= '0' && *text <= '9') {
            value = value * 10 + unsigned(*text++ - '0');
            if (value > UINT16_MAX) return false;
        }
        *fields[i] = uint16_t(value);
        if (i < 2 && *text++ != '.') return false;
    }
    if (std::strcmp(text, "-dev") == 0) parsed.development = true;
    else if (*text) return false;
    version = parsed;
    return true;
}

bool newerVersion(const Version& candidate, const Version& running) {
    if (candidate.major != running.major) return candidate.major > running.major;
    if (candidate.minor != running.minor) return candidate.minor > running.minor;
    if (candidate.patch != running.patch) return candidate.patch > running.patch;
    return running.development && !candidate.development;
}
}
