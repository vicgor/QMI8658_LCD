# QMI8658 LCD

The ESP32-S3 sketch displays acceleration, angular velocity and temperature.
Use Serial at 115200 baud. The LCD and Serial report the same acceleration
magnitude in g. A missing sample from either enabled sensor prevents an
update. An I2C error or one second without a complete sample triggers a
bus restart and sensor initialization after a two-second delay.

## Calibration

Normal builds open NVS read-only. The namespace is `qmi8658` and the key
is `accel_v1`. Its 24-byte value contains three float biases in m/s² followed
by three float scale factors, in XYZ order. The correction is
`(raw - bias) * scale`. Missing or invalid data selects `IMU RAW`.

The fit in `accel_calibration.h` belongs to one measured board. For a new
board, measure all six orientations, replace the fit with that board's
coefficients and build once with `-DQMI8658_PROVISION_CALIBRATION`.
This mode writes only a missing key and verifies the result. It preserves
existing values, including malformed ones. Reflash the normal build and
confirm `NVS loaded`, `IMU CAL` and approximately 1 g at rest.
Boards previously provisioned with another board's fit require separate
correction of the stored value. The record contains no sensor identity.

## Local checks

Run from the sketch directory using a C++11 compiler. The tests use an
in-memory NVS substitute and do not access the board.

```sh
g++ -std=c++11 -Itests/fakes tests/test_imu.cpp -o imu-test
./imu-test
g++ -std=c++11 -Itests/fakes -DQMI8658_PROVISION_CALIBRATION tests/test_imu.cpp -o imu-provision-test
./imu-provision-test
```
