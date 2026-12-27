#pragma once
#include <cassert>
#include "../../qmi8658c.h"

struct FakeWire {
    bool beginOK = true, endOK = true, present = true;
    bool neverDone = false, stuckDone = false;
    int failRead = -1, failWrite = -1, begins = 0, ends = 0;
    int reg = -1;
    uint8_t status = 3, done = 0, value = 0;

    bool begin(int, int, unsigned) { ++begins; return beginOK; }
    bool end() { ++ends; return endOK; }
    void setTimeOut(unsigned) {}
    void beginTransmission(uint8_t) { reg = -1; }
    size_t write(uint8_t address) { reg = address; return 1; }
    size_t write(uint8_t* bytes, size_t count) {
        if (reg < 0) reg = bytes[0];
        else if (reg == Qmi8658Register_Ctrl9)
            done = (bytes[0] && !neverDone) || stuckDone ? 0x80 : 0;
        return count;
    }
    int endTransmission(bool stop) { return stop && reg == failWrite ? 4 : 0; }
    size_t requestFrom(uint8_t, size_t count, bool) {
        if (reg == failRead) return 0;
        value = 0;
        if (reg == Qmi8658Register_WhoAmI && present) value = 5;
        if (reg == Qmi8658Register_StatusInt) value = done;
        if (reg == Qmi8658Register_Status0) value = status;
        if (reg == Qmi8658Register_Ax_L) value = 1;
        return count;
    }
    int read() { return value; }
};
static FakeWire Wire;
