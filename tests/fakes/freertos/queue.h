#pragma once
struct IMUData;
using QueueHandle_t = IMUData*;
void xQueueOverwrite(QueueHandle_t, const IMUData*);
