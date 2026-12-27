#pragma once

#include <Arduino.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

struct IMUData
{
    float ax;
    float ay;
    float az;

    float gx;
    float gy;
    float gz;

    float temperature;

    uint32_t timestamp;
    bool valid;
    bool calibrated;

    float accelerationG() const
    {
        return sqrtf(ax * ax + ay * ay + az * az) / 9.80665f;
    }
};

extern QueueHandle_t imuQueue;
