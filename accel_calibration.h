#pragma once

#include <Arduino.h>
#include <nvs.h>

struct AccelCalibration
{
    float bias[3]; // m/s^2
    float scale[3];

    bool valid() const
    {
        for (int i = 0; i < 3; ++i)
            if (!(fabsf(bias[i]) < 3 && scale[i] > 0.8f && scale[i] < 1.2f))
                return false;
        return true;
    }

    void apply(float xyz[3]) const
    {
        for (int i = 0; i < 3; ++i)
            xyz[i] = (xyz[i] - bias[i]) * scale[i];
    }
};

inline bool loadAccelCalibration(AccelCalibration& cal)
{
    // Six-position fit for this board only. Preserve existing calibration.
    constexpr AccelCalibration initial = {
        {-0.51751632f, -0.53737404f, -1.02187226f},
        {0.99978565f, 0.99495714f, 0.99979590f}
    };
    constexpr char key[] = "accel_v1";
    nvs_handle_t handle;
    esp_err_t err = nvs_open("qmi8658", NVS_READWRITE, &handle);
    if (err != ESP_OK)
    {
        Serial.printf("NVS open failed: %d\n", err);
        return false;
    }
    size_t size = sizeof(cal);
    err = nvs_get_blob(handle, key, &cal, &size);
    const bool create = err == ESP_ERR_NVS_NOT_FOUND;
    if (create)
    {
        err = nvs_set_blob(handle, key, &initial, sizeof(initial));
        if (err == ESP_OK) err = nvs_commit(handle);
        size = sizeof(cal);
        if (err == ESP_OK) err = nvs_get_blob(handle, key, &cal, &size);
    }
    nvs_close(handle);
    if (err != ESP_OK || size != sizeof(cal) || !cal.valid() ||
        (create && memcmp(&cal, &initial, sizeof(cal)) != 0))
    {
        Serial.printf("NVS invalid calibration (%d), using raw acceleration\n", err);
        return false;
    }
    Serial.printf("NVS %s bias=%.6f,%.6f,%.6f scale=%.6f,%.6f,%.6f\n",
                  create ? "saved and verified" : "loaded",
                  cal.bias[0], cal.bias[1], cal.bias[2],
                  cal.scale[0], cal.scale[1], cal.scale[2]);
    return true;
}
