#pragma once
#include <math.h>
#include <string.h>

struct TestSerial {
    void printf(const char*, ...) {}
    void println(const char*) {}
};
static TestSerial Serial;
