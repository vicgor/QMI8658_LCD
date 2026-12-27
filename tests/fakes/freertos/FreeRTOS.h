#pragma once
#define pdMS_TO_TICKS(ms) (ms)
inline void vTaskDelay(uint32_t ms) { fakeNow += ms; }
