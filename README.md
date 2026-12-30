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

## Display and recovery

The LCD consumer checks time after every queue wait (up to 10 ms). It starts
in INITIALIZING and allows 5 seconds for reset and gyro calibration if the
producer stays silent. The first valid sample starts LIVE (IMU CAL or IMU RAW).
Sample age uses the producer timestamp and unsigned milliseconds. At 250 ms
the LCD clears measurements and shows STALE. At 1500 ms it shows OFFLINE.
An explicit failure immediately shows ERROR during startup or acquisition.
Once OFFLINE, failed retries leave the status unchanged until a fresh valid
sample restores LIVE. Only transitions redraw the status bar.

The producer polls at roughly 50 ms intervals. It retries after 2000 ms on
initialization or transport failure, or after 1000 ms without a complete
sample. A failed Wire shutdown must succeed before the next bus start.

The active gyro calibration retains the 2200 ms settling delay and checks
STATUSINT bit 7 before NOP and again for clearing after NOP (100 ms per
phase). See [QMI8658C rev 0.9, section 5.9](https://files.waveshare.com/wiki/common/QMI8658C_datasheet_rev_0.9.pdf#page=41).
A timeout or bus failure fails initialization. Optional FIFO, motion and
pedometer callers share the failure latch but do not individually abort
all subsequent operations. They are outside the tested acquisition path.

## Reproduce the firmware builds

Use PlatformIO Core 6.2.0 from the sketch directory. The checked-in
`platformio.ini` expects the sibling checkout
`../ESP32-S3-LCD-1.9/01_Arduino_Libraries` from
[Waveshare commit 0d79f90](https://github.com/waveshareteam/ESP32-S3-LCD-1.9/tree/0d79f909069ebe40ef653fd8fc2cc2485a771480).
It supplies GFX Library for Arduino 1.5.6. No host tests enter the firmware.

- Platform espressif32 6.9.0, Arduino-ESP32 2.0.17, framework package
  `3.20017.241212+sha.dcc1105b`, Xtensa toolchain 8.4.0+2021r2-patch5.
- Board `esp32-s3-devkitc-1` with Waveshare overrides for 16 MiB QIO flash
  and 8 MiB OPI PSRAM at 80 MHz. The CPU runs at 240 MHz. The 3 MiB app
  limit comes from the verified `app3M_fat9M_16MB.csv` table.
- Both environments define `ARDUINO_USB_CDC_ON_BOOT=1`. The board supplies
  `ARDUINO_ESP32S3_DEV`, `ARDUINO_USB_MODE=1`, `ARDUINO_RUNNING_CORE=1`
  and `ARDUINO_EVENT_RUNNING_CORE=1`. Only provision adds
  `QMI8658_PROVISION_CALIBRATION`.

```sh
pio run -e normal -j 6
pio run -e provision -j 6
```

Plain `pio run` selects normal. Building provision never writes the device.
Only run that image on the board for which its coefficients were measured.
See [hardware verification and recovery](docs/HARDWARE.md) before flashing.
PlatformIO upload also writes boot and OTA metadata.

## Continuous integration

[CI](.github/workflows/ci.yml) runs on pull requests targeting `main`
and pushes to `main`. It reports five checks on Ubuntu 24.04: the GFX
suite, native C++ tests in each mode and both PlatformIO builds.
The firmware jobs use a sparse checkout of Arduino_GFX from the
pinned Waveshare checkout. No board, serial port or upload is involved.

To reproduce the checks locally, run the tests below and build with the
sibling checkout described above. CI uses uv 0.11.3 with Python 3.12.

```sh
uv tool run --python 3.12 --from platformio==6.2.0 pio run -e normal -j 6
uv tool run --python 3.12 --from platformio==6.2.0 pio run -e provision -j 6
```

## Local checks

PlatformIO Core 6.2.0 includes the version parser for normal builds.
For standalone GFX tests, use Python 3.10+ and uv. The command below
provides the tested parser version without a global install. The tests
use temporary manifests and do not access hardware.

```sh
uv run --python 3.12 --no-project --with semantic-version==2.10.0 python tests/test_check_gfx.py -v
```

With g++ on PATH, run the following in PowerShell from the sketch directory.
The tests substitute NVS, Wire, the queue and time. They never access a board.

```powershell
foreach ($mode in 'normal','provision') {
    $flags = @()
    if ($mode -eq 'provision') { $flags += '-DQMI8658_PROVISION_CALIBRATION' }
    foreach ($test in 'test_imu','test_recovery') {
        $exe = "$env:TEMP/$test-$mode.exe"
        g++ -std=c++11 -Itests/fakes @flags "tests/$test.cpp" -o $exe
        if ($LASTEXITCODE) { throw "Compilation failed for $test ($mode)" }
        & $exe
        if ($LASTEXITCODE) { throw "Test failed for $test ($mode)" }
    }
}
```
