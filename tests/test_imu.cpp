#include <cassert>
#include <initializer_list>
#include "../accel_calibration.h"
#include "../imu_status.h"

int main() {
    for (int status = 0; status < 256; ++status) {
        assert(!imuDataReady(status, 0));
        assert(imuDataReady(status, 1) == bool(status & 1));
        assert(imuDataReady(status, 2) == bool(status & 2));
        assert(imuDataReady(status, 3) == ((status & 3) == 3));
    }

    const uint32_t start = UINT32_MAX - 100;
    ImuMonitor lcd(start);
    using S = ImuStatus;
    assert(lcd.update(start + 3500u, false, false, 0) == S::INITIALIZING);
    assert(lcd.update(start + 5000u, false, false, 0) == S::OFFLINE);
    ImuMonitor first(0);
    assert(first.update(10, true, false, 0) == S::ERROR);
    assert(first.update(1510, false, false, 0) == S::OFFLINE);
    // Failed retries must not trigger a one-frame ERROR redraw while offline.
    for (uint32_t now = 1520; now <= 4020; now += 10) {
        const bool retryFailed = now == 2010 || now == 4010;
        assert(first.update(now, retryFailed, false, 0) == S::OFFLINE);
        assert(!first.newSample);
    }
    assert(first.update(4030, true, true, 3700) == S::OFFLINE);
    assert(first.update(4040, true, true, 4040) == S::LIVE);
    assert(first.newSample);
    assert(first.update(4050, true, false, 0) == S::ERROR);
    ImuMonitor delayed(0);
    assert(delayed.update(900, true, true, 600) == S::STALE);
    assert(!delayed.newSample);
    assert(delayed.update(2100, false, false, 0) == S::OFFLINE);
    assert(delayed.update(2200, true, true, 2100) == S::LIVE);
    assert(delayed.newSample);
    assert(delayed.update(2350, false, false, 0) == S::STALE);
    assert(!delayed.newSample);
    ImuMonitor live(start);
    assert(live.update(start, true, true, start) == S::LIVE);
    assert(live.update(start + 249u, false, false, 0) == S::LIVE);
    assert(live.update(start + 250u, false, false, 0) == S::STALE);
    assert(live.update(start + 1499u, true, true, start) == S::STALE);
    assert(live.update(start + 1500u, false, false, 0) == S::OFFLINE);
    assert(live.update(2000, true, true, 2000) == S::LIVE);
    assert(live.update(2001, true, false, 0) == S::ERROR);
    assert(live.update(3000, false, false, 0) == S::ERROR);
    assert(live.update(3500, false, false, 0) == S::OFFLINE);
    assert(live.update(3501, true, true, 3501) == S::LIVE);

    AccelCalibration cal = {};
    auto check = [&](bool expected) {
        const FakeNvs before = db;
        assert(loadAccelCalibration(cal) == expected);
        assert(db.opens == db.closes && db.opens == (db.openError ? 0 : 1));
#ifdef QMI8658_PROVISION_CALIBRATION
        assert(db.mode == NVS_READWRITE);
        if (before.setError || before.commitError || before.verifyError || before.mismatch) {
            assert(db.writes == 1 && db.commits == (before.setError ? 0 : 1));
            assert(db.reads == ((before.verifyError || before.mismatch) ? 2 : 1));
        }
#else
        assert(db.mode == NVS_READONLY && !db.writes && !db.commits);
#endif
        if (before.stored || before.emptyRecord || db.getError || db.openError) {
            assert(!db.writes && !db.commits && db.stored == before.stored);
            assert(memcmp(before.blob, db.blob, sizeof(db.blob)) == 0);
        }
        db = FakeNvs{};
    };
    db.openError = -1;
    check(false);
    db.getError = -1;
    check(false);
#ifdef QMI8658_PROVISION_CALIBRATION
    db.setError = -1;
    check(false);
    db.commitError = -1;
    check(false);
    db.verifyError = -1;
    check(false);
    db.mismatch = true;
    check(false);
    assert(loadAccelCalibration(cal));
    assert(db.writes == 1 && db.commits == 1 && db.reads == 2 && db.opens == db.closes);
    float tilt[] = {-1.2625f, -5.4185f, 7.463875f};
    cal.apply(tilt);
    float g = sqrtf(tilt[0]*tilt[0] + tilt[1]*tilt[1] + tilt[2]*tilt[2]) / 9.80665f;
    assert(fabsf(g - 1) < 0.001f);
    db = FakeNvs{};
#else
    check(false);
#endif
    const AccelCalibration custom = {{1, -1, 0}, {1, 1, 1.1f}};
    auto record = [&](AccelCalibration value, size_t size, bool expected) {
        memcpy(db.blob, &value, sizeof(value));
        db.stored = size;
        check(expected);
    };
    db.emptyRecord = true;
    record(custom, 0, false);
    record(custom, 23, false);
    record(custom, 25, false);
    record(custom, 24, true);
    float xyz[] = {2, 1, 10};
    cal.apply(xyz);
    assert(xyz[0] == 1 && xyz[1] == 2 && xyz[2] == 11);
    for (int i = 0; i < 3; ++i) {
        for (float b : {NAN, INFINITY, -INFINITY, -3.f, 3.f, 2.999f, -2.999f}) {
            auto value = custom;
            value.bias[i] = b;
            record(value, 24, fabsf(b) < 3.f);
        }
        for (float s : {NAN, INFINITY, -INFINITY, 0.8f, 1.2f, 0.801f, 1.199f}) {
            auto value = custom;
            value.scale[i] = s;
            record(value, 24, s > 0.8f && s < 1.2f);
        }
    }
}
