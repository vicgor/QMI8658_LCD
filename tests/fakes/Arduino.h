#pragma once
#include <math.h>
#include <string.h>
#include <stdint.h>

static uint32_t fakeNow;
inline uint32_t millis() { return fakeNow; }
inline void delayMicroseconds(unsigned) {}

struct TestSerial {
    void printf(const char*, ...) {}
    void println(const char*) {}
};
static TestSerial Serial;
