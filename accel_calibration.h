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

static_assert(sizeof(AccelCalibration) == 24, "accel_v1 must occupy 24 bytes");

inline bool loadAccelCalibration(AccelCalibration& cal)
{
    // Enable only when provisioning the board measured with this fit.
#ifdef QMI8658_PROVISION_CALIBRATION
    constexpr AccelCalibration initial = {
        {-0.51751632f, -0.53737404f, -1.02187226f},
        {0.99978565f, 0.99495714f, 0.99979590f}
    };
    constexpr auto mode = NVS_READWRITE;
#else
    constexpr auto mode = NVS_READONLY;
#endif
    constexpr char key[] = "accel_v1";
    nvs_handle_t handle;
    esp_err_t err = nvs_open("qmi8658", mode, &handle);
    if (err != ESP_OK)
    {
        Serial.printf("NVS unavailable (%d), using raw acceleration\n", err);
        return false;
    }
    size_t size = sizeof(cal);
    err = nvs_get_blob(handle, key, &cal, &size);
    const char* source = "loaded";
#ifdef QMI8658_PROVISION_CALIBRATION
    if (err == ESP_ERR_NVS_NOT_FOUND && initial.valid())
    {
        err = nvs_set_blob(handle, key, &initial, sizeof(initial));
        if (err == ESP_OK) err = nvs_commit(handle);
        size = sizeof(cal);
        if (err == ESP_OK) err = nvs_get_blob(handle, key, &cal, &size);
        if (err == ESP_OK && (size != sizeof(initial) ||
                              memcmp(&cal, &initial, sizeof(initial)) != 0))
        {
            nvs_close(handle);
            Serial.println("NVS verification failed, using raw acceleration");
            return false;
        }
        source = "saved and verified";
    }
#endif
    nvs_close(handle);
    if (err != ESP_OK || size != sizeof(cal) || !cal.valid())
    {
        Serial.printf("NVS invalid calibration (%d), using raw acceleration\n", err);
        return false;
    }
    Serial.printf("NVS %s bias=%.6f,%.6f,%.6f scale=%.6f,%.6f,%.6f\n",
                  source,
                  cal.bias[0], cal.bias[1], cal.bias[2],
                  cal.scale[0], cal.scale[1], cal.scale[2]);
    return true;
}
