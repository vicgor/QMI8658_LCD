#pragma once
#include <cstring>

using nvs_handle_t = int;
using esp_err_t = int;
enum { ESP_OK, ESP_ERR_NVS_NOT_FOUND, NVS_READONLY, NVS_READWRITE };
static int mode, writes, commits;
static unsigned char blob[24];
static size_t stored;
static bool unavailable;

inline int nvs_open(const char*, int access, int* handle) {
    *handle = 1;
    mode = access;
    return unavailable ? ESP_ERR_NVS_NOT_FOUND : ESP_OK;
}
inline int nvs_get_blob(int, const char*, void* out, size_t* size) {
    if (!stored) return ESP_ERR_NVS_NOT_FOUND;
    if (*size < stored) return -1;
    memcpy(out, blob, stored);
    *size = stored;
    return ESP_OK;
}
inline int nvs_set_blob(int, const char*, const void* src, size_t size) {
    if (mode != NVS_READWRITE || size != sizeof(blob)) return -1;
    ++writes;
    memcpy(blob, src, size);
    stored = size;
    return ESP_OK;
}
inline int nvs_commit(int) { ++commits; return ESP_OK; }
inline void nvs_close(int) {}
