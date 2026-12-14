#pragma once

#include "domain.hpp"

namespace osb {
struct DiscoveredScale {
    char address[18]{};
    char name[32]{};
    int rssi = 0;
};
using RecordSink = void (*)(const char*, const Measurement&);
void startScaleWorker(RecordSink sink);
void configureScale(const char* mac, bool history);
void scanEnabled(bool enabled);
unsigned discoveredScales(DiscoveredScale* output, unsigned capacity);
const char* scaleStatus();
}
