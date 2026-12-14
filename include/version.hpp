#pragma once
#include <cstdint>

namespace osb {
struct Version {
    uint16_t major = 0, minor = 0, patch = 0;
    bool development = false;
};
bool parseVersion(const char* text, Version& version);
bool newerVersion(const Version& candidate, const Version& running);
}
