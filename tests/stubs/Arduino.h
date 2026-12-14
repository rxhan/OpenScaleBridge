#pragma once

#include <arpa/inet.h>

class IPAddress {
public:
    bool fromString(const char* value) {
        return inet_pton(AF_INET, value, &address_) == 1;
    }

    bool operator!=(const IPAddress& other) const {
        return address_.s_addr != other.address_.s_addr;
    }

private:
    in_addr address_{};
};
