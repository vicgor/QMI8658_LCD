#pragma once
#include <stdint.h>

inline bool imuDataReady(uint8_t status, uint8_t enabled)
{
    const uint8_t required = enabled & 0x03;
    return required != 0 && (status & required) == required;
}
