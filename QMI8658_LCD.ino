#include <Arduino.h>

#include "qmi8658c.h"
#include "i2c_bsp.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "imu_data.h"
#include "display.h"

// ========================================
// Global queue
// ========================================

QueueHandle_t imuQueue = nullptr;

// ========================================
// Setup
// ========================================

void setup()
{
    Serial.begin(115200);

    delay(500);

    Serial.println();
    Serial.println("===== HARDWARE INFO =====");

    Serial.printf(
        "Chip: %s\n",
        ESP.getChipModel()
    );

    Serial.printf(
        "CPU: %u MHz\n",
        ESP.getCpuFreqMHz()
    );

    Serial.printf(
        "Cores: %u\n",
        ESP.getChipCores()
    );

    Serial.printf(
        "Flash: %u MB\n",
        ESP.getFlashChipSize() / 1024 / 1024
    );

    Serial.printf(
        "PSRAM: %u KB\n",
        ESP.getPsramSize() / 1024
    );

    Serial.printf(
        "Free PSRAM: %u KB\n",
        ESP.getFreePsram() / 1024
    );

    Serial.printf(
        "Heap: %u KB\n",
        ESP.getHeapSize() / 1024
    );

    Serial.printf(
        "Free Heap: %u KB\n",
        ESP.getFreeHeap() / 1024
    );

    Serial.printf(
        "Sketch: %u KB\n",
        ESP.getSketchSize() / 1024
    );

    Serial.printf(
        "SDK: %s\n",
        ESP.getSdkVersion()
    );

    Serial.println("=========================");

    Serial.println();
    Serial.println("============================");
    Serial.println("ESP32-S3 QMI8658 LCD");
    Serial.println("============================");

    // Initialize LCD
    if (!displayInit())
    {
        Serial.println("ERROR: LCD init failed");
    }

    // Initialize I2C
    I2C_master_Init();

    Serial.println("I2C initialized");

    // Create measurement queue
    imuQueue = xQueueCreate(
        1,
        sizeof(IMUData)
    );

    if (imuQueue == nullptr)
    {
        Serial.println("ERROR: Queue creation failed");

        while (true)
        {
            delay(1000);
        }
    }

    Serial.println("IMU queue created");

    // Start sensor task
    BaseType_t result = xTaskCreate(
        qmi8658c_example,
        "QMI8658_Task",
        4096,
        nullptr,
        2,
        nullptr
    );

    if (result != pdPASS)
    {
        Serial.println("ERROR: Task creation failed");

        while (true)
        {
            delay(1000);
        }
    }

    Serial.println("QMI8658 task started");
    Serial.println("Waiting for sensor data...");
}

// ========================================
// Main loop
// ========================================

void loop()
{
    IMUData data;

    if (xQueueReceive(
        imuQueue,
        &data,
        pdMS_TO_TICKS(100)
    ) == pdTRUE)
    {
        displayUpdate(data);
    }

    delay(1);
}