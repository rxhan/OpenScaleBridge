#pragma once

#include <ArduinoJson.h>
#include <esp_http_server.h>

namespace osb {
void otaStatus(JsonObject result);
const char* startReleaseOperation(bool install, const char* confirmedVersion);
esp_err_t uploadFirmware(httpd_req_t* request);
}
