#pragma once

#include <Arduino.h>
#include <Arduino_GFX_Library.h>
#include <math.h>

#include "imu_data.h"
#include "imu_status.h"

// ========================================
// Display configuration
// ========================================

constexpr int LCD_RST  = 9;
constexpr int LCD_SCLK = 10;
constexpr int LCD_DC   = 11;
constexpr int LCD_CS   = 12;
constexpr int LCD_MOSI = 13;
constexpr int LCD_BL   = 14;

constexpr int LCD_WIDTH  = 170;
constexpr int LCD_HEIGHT = 320;

// ========================================
// Colors RGB565
// ========================================

constexpr uint16_t C_BLACK  = 0x0000;
constexpr uint16_t C_WHITE  = 0xFFFF;
constexpr uint16_t C_RED    = 0xF800;
constexpr uint16_t C_GREEN  = 0x07E0;
constexpr uint16_t C_BLUE   = 0x03FF;
constexpr uint16_t C_CYAN   = 0x07FF;
constexpr uint16_t C_YELLOW = 0xFFE0;
constexpr uint16_t C_GRAY   = 0x4208;
constexpr uint16_t C_SILVER = 0xBDF7;
constexpr uint16_t C_ORANGE = 0xFD20;

// ========================================
// SPI bus
// ========================================

static Arduino_DataBus *bus =
    new Arduino_HWSPI(
        LCD_DC,
        LCD_CS,
        LCD_SCLK,
        LCD_MOSI
    );

// ========================================
// ST7789 display
// ========================================

static Arduino_GFX *gfx =
    new Arduino_ST7789(
        bus,
        LCD_RST,
        0,
        true,
        LCD_WIDTH,
        LCD_HEIGHT,
        35,
        0,
        35,
        0
    );

static bool displayReady = false;

// ========================================
// Text helper
// ========================================

static void drawText(
    int x,
    int y,
    const char* text,
    uint16_t color,
    uint8_t size = 1
)
{
    gfx->setTextSize(size);

    gfx->setTextColor(
        color,
        C_BLACK
    );

    gfx->setCursor(x, y);

    gfx->print(text);
}

// ========================================
// Numeric value helper
// ========================================

static void drawValue(
    int x,
    int y,
    float value,
    uint16_t color,
    int precision = 2
)
{
    char buffer[24];

    snprintf(
        buffer,
        sizeof(buffer),
        "%8.*f",
        precision,
        value
    );

    drawText(
        x,
        y,
        buffer,
        color,
        2
    );
}

// ========================================
// Display initialization
// ========================================

static bool displayInit()
{
    pinMode(LCD_BL, OUTPUT);

    digitalWrite(LCD_BL, HIGH);

    if (!gfx->begin(40000000))
    {
        Serial.println("LCD init failed");

        return false;
    }

    gfx->fillScreen(C_BLACK);

    gfx->setTextWrap(false);

    digitalWrite(LCD_BL, LOW);

    displayReady = true;

    // Header
    drawText(
        12, 8,
        "QMI8658 IMU",
        C_CYAN,
        2
    );

    drawText(
        30, 31,
        "WAVESHARE ESP32-S3",
        C_SILVER
    );

    gfx->drawFastHLine(
        0, 45, 170, C_GRAY
    );

    // Accelerometer
    drawText(
        8, 54,
        "ACCELEROMETER",
        C_GREEN
    );

    drawText(
        128, 54,
        "m/s2",
        C_SILVER
    );

    drawText(8, 70,  "X:", C_RED,   2);
    drawText(8, 92,  "Y:", C_GREEN, 2);
    drawText(8, 114, "Z:", C_BLUE,  2);

    drawText(8, 136, "G:", C_CYAN, 2);

    gfx->drawFastHLine(
        0, 159, 170, C_GRAY
    );

    // Gyroscope
    drawText(
        8, 168,
        "GYROSCOPE",
        C_YELLOW
    );

    drawText(
        128, 168,
        "rad/s",
        C_SILVER
    );

    drawText(8, 184, "X:", C_RED,   2);
    drawText(8, 206, "Y:", C_GREEN, 2);
    drawText(8, 228, "Z:", C_BLUE,  2);

    gfx->drawFastHLine(
        0, 251, 170, C_GRAY
    );

    // Temperature
    drawText(
        8, 260,
        "CHIP TEMPERATURE",
        C_ORANGE
    );

    drawText(
        8, 276,
        "T:",
        C_ORANGE,
        2
    );

    drawText(
        145, 276,
        "C",
        C_ORANGE,
        2
    );

    gfx->drawFastHLine(
        0, 298, 170, C_GRAY
    );

    drawText(
        8, 305,
        "IMU INITIALIZING",
        C_YELLOW
    );

    Serial.println("LCD initialized");

    return true;
}

// ========================================
// Display update
// ========================================

static void displayUpdate(
    const IMUData& data, ImuStatus status, bool changed
)
{
    if (!displayReady)
    {
        return;
    }

    if (status != ImuStatus::LIVE)
    {
        for (int y : {70, 92, 114, 136, 184, 206, 228, 276})
            gfx->fillRect(42, y, 96, 16, C_BLACK);
        gfx->fillRect(0, 300, 170, 20, C_BLACK);
        const char* message = status == ImuStatus::STALE ? "IMU STALE" :
                              status == ImuStatus::ERROR ? "IMU ERROR - RETRY" : "IMU OFFLINE";
        drawText(20, 305, message, status == ImuStatus::STALE ? C_YELLOW : C_RED);
        return;
    }


    // Accelerometer
    drawValue(
        42, 70,
        data.ax,
        C_WHITE
    );

    drawValue(
        42, 92,
        data.ay,
        C_WHITE
    );

    drawValue(
        42, 114,
        data.az,
        C_WHITE
    );

    // Total acceleration in g
    drawValue(
        42, 136,
        data.accelerationG(),
        C_CYAN,
        3
    );

    // Gyroscope
    drawValue(
        42, 184,
        data.gx,
        C_WHITE,
        3
    );

    drawValue(
        42, 206,
        data.gy,
        C_WHITE,
        3
    );

    drawValue(
        42, 228,
        data.gz,
        C_WHITE,
        3
    );

    // Temperature
    drawValue(
        42, 276,
        data.temperature,
        C_ORANGE
    );

    // Status
    if (changed)
    {
        gfx->fillRect(
            0, 300,
            170, 20,
            C_BLACK
        );

        gfx->fillCircle(
            10, 309,
            4,
            C_GREEN
        );

        drawText(
            20, 305,
            data.calibrated ? "IMU CAL" : "IMU RAW",
            data.calibrated ? C_GREEN : C_YELLOW
        );

        drawText(
            115, 305,
            "20Hz",
            C_SILVER
        );

    }
}
