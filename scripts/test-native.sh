#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p .build
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pedantic -Iinclude -Itests/stubs \
    src/domain.cpp src/payload.cpp src/version.cpp src/storage.cpp src/runalyze.cpp tests/native.cpp \
    -o .build/native-tests
.build/native-tests
if [[ -n "${OSB_ARDUINOJSON_INCLUDE:-}" ]]; then
    "${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
        -Iinclude -Itests/stubs -isystem "$OSB_ARDUINOJSON_INCLUDE" \
        src/domain.cpp src/web_config.cpp tests/native_config.cpp -o .build/native-config-tests
    .build/native-config-tests
fi
