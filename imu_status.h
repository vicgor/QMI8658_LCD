#pragma once
#include <stdint.h>

inline bool imuDataReady(uint8_t status, uint8_t enabled)
{
    const uint8_t required = enabled & 0x03;
    return required != 0 && (status & required) == required;
}

enum class ImuStatus { INITIALIZING, LIVE, STALE, ERROR, OFFLINE };

// Only the LCD consumer owns this clock. Queue arrival is not sample time.
struct ImuMonitor
{
    static constexpr uint32_t staleMs = 250;
    static constexpr uint32_t offlineMs = 1500;
    static constexpr uint32_t startupMs = 5000;
    ImuStatus state = ImuStatus::INITIALIZING;
    uint32_t reference;
    bool newSample = false;

    explicit ImuMonitor(uint32_t start) : reference(start) {}

    ImuStatus update(uint32_t now, bool received, bool valid, uint32_t timestamp)
    {
        newSample = received && valid && now - timestamp < staleMs;
        if (state == ImuStatus::OFFLINE && !newSample) return state;
        if (received && !valid)
        {
            if (state == ImuStatus::INITIALIZING) reference = now;
            return state = ImuStatus::ERROR;
        }
        if (newSample)
        {
            reference = timestamp;
            return state = ImuStatus::LIVE;
        }
        if (state == ImuStatus::INITIALIZING)
        {
            // Allow reset, gyro calibration and first sample, but bound a dead startup.
            if (!received && now - reference < startupMs) return state;
            if (!received) return state = ImuStatus::OFFLINE;
            reference = timestamp;
            state = ImuStatus::STALE;
        }
        if (now - reference >= offlineMs) state = ImuStatus::OFFLINE;
        else if (state == ImuStatus::LIVE && now - reference >= staleMs)
            state = ImuStatus::STALE;
        return state;
    }
};
