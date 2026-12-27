#include <cassert>
#include "../accel_calibration.h"
#include "../imu_status.h"

int main() {
    for (int status = 0; status < 256; ++status) {
        assert(!imuDataReady(status, 0));
        assert(imuDataReady(status, 1) == bool(status & 1));
        assert(imuDataReady(status, 2) == bool(status & 2));
        assert(imuDataReady(status, 3) == ((status & 3) == 3));
    }

    AccelCalibration cal = {};
    unavailable = true;
    assert(!loadAccelCalibration(cal));
    unavailable = false;
#ifdef QMI8658_PROVISION_CALIBRATION
    assert(loadAccelCalibration(cal));
    assert(writes == 1 && commits == 1);
    float tilt[] = {-1.2625f, -5.4185f, 7.463875f};
    cal.apply(tilt);
    float g = sqrtf(tilt[0]*tilt[0] + tilt[1]*tilt[1] + tilt[2]*tilt[2]) / 9.80665f;
    assert(fabsf(g - 1) < 0.001f);
#else
    assert(!loadAccelCalibration(cal));
    assert(mode == NVS_READONLY && writes == 0 && commits == 0);
#endif
    const int before = writes;
    AccelCalibration custom = {{1, -1, 0}, {1, 1, 1.1f}};
    static_assert(sizeof(custom) == sizeof(blob), "Unexpected NVS layout");
    memcpy(blob, &custom, sizeof(custom));
    stored = sizeof(custom);
    assert(loadAccelCalibration(cal));
    float xyz[] = {2, 1, 10};
    cal.apply(xyz);
    assert(xyz[0] == 1 && xyz[1] == 2 && xyz[2] == 11);
    --stored;
    assert(!loadAccelCalibration(cal));
    custom.scale[0] = NAN;
    stored = sizeof(custom);
    memcpy(blob, &custom, stored);
    assert(!loadAccelCalibration(cal));
    assert(writes == before && commits == before);
}
