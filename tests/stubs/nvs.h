#pragma once
#include <cstddef>
#include <cstdint>

using nvs_handle_t = unsigned;
using esp_err_t = int;
constexpr int ESP_OK = 0;
constexpr int ESP_ERR_NVS_NOT_FOUND = 1;
constexpr int ESP_ERR_NVS_INVALID_LENGTH = 2;
constexpr int NVS_READWRITE = 1;
int nvs_open(const char*, int, nvs_handle_t*);
int nvs_open_from_partition(const char*, const char*, int, nvs_handle_t*);
int nvs_set_blob(nvs_handle_t, const char*, const void*, size_t);
int nvs_get_blob(nvs_handle_t, const char*, void*, size_t*);
int nvs_commit(nvs_handle_t);
int nvs_get_u8(nvs_handle_t, const char*, uint8_t*);
int nvs_set_u8(nvs_handle_t, const char*, uint8_t);
int nvs_get_u32(nvs_handle_t, const char*, uint32_t*);
int nvs_set_u32(nvs_handle_t, const char*, uint32_t);
int nvs_erase_all(nvs_handle_t);
int nvs_erase_key(nvs_handle_t, const char*);
