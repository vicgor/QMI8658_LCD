// Single translation unit so the fake clock and Wire are shared with the driver.
#include "../i2c_bsp.cpp"
#include "../qmi8658c.cpp"

static IMUData latest;
QueueHandle_t imuQueue = &latest;
static int publications;

void xQueueOverwrite(QueueHandle_t queue, const IMUData* data) {
    ++publications;
    *queue = *data;
}

int main() {
    SensorRecovery sensor;
    auto failure = [&]() {
        int before = publications;
        assert(sensor.step(nullptr) == 2000);
        assert(publications == before + 1 && !latest.valid && latest.ax == 0);
        assert(!sensor.initialized);
        fakeNow += 2000;
    };
    auto success = [&]() {
        int before = publications;
        assert(sensor.step(nullptr) == 50);
        assert(publications == before + 1 && latest.valid && latest.ax != 0);
        assert(sensor.initialized && latest.timestamp == fakeNow);
    };

    Wire.beginOK = false;
    failure();
    assert(Wire.ends == 0);
    Wire.beginOK = true;
    Wire.present = false;
    failure();
    Wire.present = true;
    Wire.failWrite = Qmi8658Register_Ctrl2;
    failure();
    Wire.failWrite = Qmi8658Register_Ctrl9;
    failure();
    Wire.failWrite = -1;
    Wire.failRead = Qmi8658Register_StatusInt;
    failure();
    Wire.failRead = -1;
    Wire.neverDone = true;
    fakeNow = UINT32_MAX - 2250;
    const uint32_t started = fakeNow;
    failure();
    // Reset, gyro settling, command timeout, then the retry interval.
    assert(fakeNow - started == 10 + 2200 + 100 + 2000);
    Wire.neverDone = false;
    Wire.stuckDone = true;
    failure();
    Wire.stuckDone = false;
    Wire.status = 0;
    const int pending = publications;
    assert(sensor.step(nullptr) == 50 && publications == pending);
    assert(sensor.initialized);
    Wire.status = 3;
    success();

    fakeNow = UINT32_MAX - 500;
    success();
    const int before = publications;
    Wire.status = 1;
    fakeNow += 999;
    assert(sensor.step(nullptr) == 50 && publications == before);
    Wire.status = 2;
    ++fakeNow;
    failure();
    Wire.status = 3;
    success();

    Wire.endOK = false;
    Wire.failRead = Qmi8658Register_Ax_L;
    failure();
    const int starts = Wire.begins;
    Wire.failRead = -1;
    failure();
    failure();
    assert(Wire.begins == starts);
    Wire.endOK = true;
    success();
    assert(Wire.begins == starts + 1);
    Wire.failRead = Qmi8658Register_Tempearture_L;
    failure();
    Wire.failRead = -1;
    success();
    const IMUData raw = latest;
    const AccelCalibration cal = {{1, -1, 0}, {1, 1, 1.1f}};
    assert(sensor.step(&cal) == 50 && latest.valid && latest.calibrated);
    assert(latest.ax == raw.ax - 1 && latest.ay == raw.ay + 1);
    assert(latest.az == raw.az * 1.1f && latest.gx == raw.gx);
}
