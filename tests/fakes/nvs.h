#pragma once
#include <cassert>
#include <cstring>
#include "esp_err.h"

using nvs_handle_t = int;
using esp_err_t = int;
enum { ESP_ERR_NVS_NOT_FOUND = 1, NVS_READONLY, NVS_READWRITE };

struct FakeNvs {
    int openError = 0, getError = 0, setError = 0, commitError = 0, verifyError = 0;
    bool mismatch = false, emptyRecord = false;
    int mode = -1, opens = 0, closes = 0, reads = 0, writes = 0, commits = 0;
    size_t stored = 0;
    unsigned char blob[25] = {};
    void check(int handle, const char* key = "accel_v1") const {
        assert(handle == 1 && opens == closes + 1);
        assert(strcmp(key, "accel_v1") == 0);
    }
};
static FakeNvs db;

inline int nvs_open(const char* name, int access, int* handle) {
    assert(strcmp(name, "qmi8658") == 0);
    db.mode = access;
    if (db.openError) return db.openError;
    ++db.opens;
    *handle = 1;
    return ESP_OK;
}
inline int nvs_get_blob(int handle, const char* key, void* out, size_t* size) {
    db.check(handle, key);
    ++db.reads;
    if (db.getError) return db.getError;
    if (db.reads > 1 && db.verifyError) return db.verifyError;
    if (!db.stored && !db.emptyRecord) return ESP_ERR_NVS_NOT_FOUND;
    if (*size < db.stored) return -1;
    memcpy(out, db.blob, db.stored);
    *size = db.stored;
    if (db.reads > 1 && db.mismatch) static_cast<unsigned char*>(out)[0] ^= 1;
    return ESP_OK;
}
inline int nvs_set_blob(int handle, const char* key, const void* src, size_t size) {
    db.check(handle, key);
    ++db.writes;
    assert(db.mode == NVS_READWRITE && size == 24 && !db.stored && !db.emptyRecord);
    if (db.setError) return db.setError;
    memcpy(db.blob, src, size);
    db.stored = size;
    return ESP_OK;
}
inline int nvs_commit(int handle) {
    db.check(handle);
    ++db.commits;
    return db.commitError;
}
inline void nvs_close(int handle) {
    db.check(handle);
    ++db.closes;
}
