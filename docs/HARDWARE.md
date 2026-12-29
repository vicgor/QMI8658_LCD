# Waveshare ESP32-S3-LCD-1.9 hardware profile

## Read-only investigation before the change

The [vendor board specification](https://www.waveshare.com/wiki/ESP32-S3-LCD-1.9)
and the [Arduino IDE settings](https://github.com/waveshareteam/ESP32-S3-LCD-1.9/blob/0d79f909069ebe40ef653fd8fc2cc2485a771480/Tools%20Configuration.png)
identify an ESP32-S3R8 with external quad flash and embedded octal PSRAM.
ROM-only esptool 4.11.0 inspection of the target reported ESP32-S3 rev 0.2,
40 MHz crystal, 16 MiB quad flash and 8 MiB embedded PSRAM (AP_3v3).
The installed boot image header at 0x0000 identifies ESP32-S3, 16 MiB,
80 MHz and DIO startup. PlatformIO encodes DIO in the header for a QIO
bootloader. No bootloader replacement is planned.

| Setting | Previous PlatformIO | Target / Arduino IDE |
| --- | --- | --- |
| CPU and USB | 240 MHz, USB CDC at boot | Unchanged |
| Flash | 8 MiB, QIO 80 MHz | 16 MiB, QIO 80 MHz |
| PSRAM | Disabled, qio_qspi SDK | 8 MiB OPI, qio_opi SDK at 80 MHz |
| Partition scheme | default_8MB.csv | app3M_fat9M_16MB.csv |
| Maximum app | 0x330000 | 0x300000 (3 MiB) |

The following ranges are start + size in hex. The partition table starts
at 0x8000. Reading its 3072 bytes matched the framework-generated 16 MiB
table, including labels, types, flags and checksum. SHA-256
`ACE02503447D0F470692E65FA76002F2D77A92DC81CD3813D8AA66718D716DA9`.

| Partition | Old build profile | Verified device |
| --- | --- | --- |
| nvs | 0x9000 + 0x5000 | 0x9000 + 0x5000 |
| otadata | 0xE000 + 0x2000 | 0xE000 + 0x2000 |
| app0 | 0x10000 + 0x330000 | 0x10000 + 0x300000 |
| app1 | 0x340000 + 0x330000 | 0x310000 + 0x300000 |
| filesystem | SPIFFS 0x670000 + 0x180000 | FFat 0x610000 + 0x9E0000 |
| coredump | 0x7F0000 + 0x10000 | 0xFF0000 + 0x10000 |

`board_upload.maximum_size` is explicitly set to 3145728 bytes (0x300000).
Espressif32 6.9.0 replaces this value with the selected app0 size from
the CSV before checking program size. Keep both values in sync.

No partition migration is required. The old size limit allowed a binary
to run 192 KiB into app1. A full upload with the old profile could remap
app1 and the filesystem, and place a crash dump inside FFat. Even with
the correct profile, full uploads replace the bootloader, partition table
and OTA selection data. The old 8 MiB profile successfully ran when only
the small application was written at 0x10000.

Preserve the complete NVS range [0x9000, 0xE000), including the 24-byte
`qmi8658/accel_v1` record. Never erase flash, format the filesystem or
use provisioning as a recovery mechanism. The normal application opens
the calibration namespace read-only. Provisioning is opt-in and specific
to the measured sensor.

## Building from the repository root

Use PlatformIO Core 6.2.0 and the sibling Waveshare checkout linked above
at commit `0d79f909069ebe40ef653fd8fc2cc2485a771480`. The pre-build check
requires GFX Library for Arduino 1.5.6 under
`../ESP32-S3-LCD-1.9/01_Arduino_Libraries/GFX_Library_for_Arduino`.
Use an unmodified vendor library. The check scans the immediate library
directories under every `lib_extra_dirs` entry. The scan covers only these
roots and excludes the project's `lib/`, `.pio/libdeps` and global PlatformIO
library storage. The check recognizes the vendor folder, the manifest
name `GFX Library for Arduino` (case-insensitive), or a public
`Arduino_GFX_Library.h` at the library root or under `src/`. Renaming a
folder cannot hide a conflicting copy with that name or header.
Missing search paths are skipped with a warning on stderr showing the full
path. The check must find at least one candidate. Every candidate must have
a readable UTF-8 manifest with exactly one `version=1.5.6` declaration.
Whitespace around the key and value is ignored. Conflicting versions fail
the build regardless of directory order.

PlatformIO `.pio-link` files in these search roots are checked alongside
ordinary directories. A `symlink://` target in `spec.uri` can be absolute
or relative to the link's saved `cwd`. The check is stricter than PlatformIO
for relative targets and stops the build with the link path and reason
unless the link file specifies an absolute `cwd`. The target library is checked
directly, without scanning its siblings. Conflicts report the link,
manifest and version. Missing or non-directory targets produce a warning
and are skipped. Unreadable or malformed link files stop the build with
the link path and reason.

The link's `spec` object accepts only the fields emitted by PlatformIO
Core 6.2.0's `PackageSpec.as_dict()`. The `uri` string is required.
Optional fields are `owner`, `name`, `requirements` (strings) and `id`
(integer, excluding booleans). Each optional field also accepts `null`.
Unknown fields and `raw` are rejected before resolving the target because
`raw` can override the URI that the pre-build check inspects.

The check uses PlatformIO Core's `semantic_version.SimpleSpec` parser for
nonempty `spec.requirements` strings. Omitted, `null` and empty values mean
no constraint. Expressions such as `^1.5.0` are valid. Whitespace alone or
`not-a-version` stops the build with the link path, field and reason.
Like PlatformIO's local link discovery, this checks syntax only. A link
with `>=2.0.0` can point to Arduino_GFX 1.5.6. The independent manifest
check rejects 1.5.5 even when the link specifies `>=1.0.0`.

The shared environment pins Espressif32 6.9.0, Arduino-ESP32 2.0.17
(`3.20017.241212+sha.dcc1105b`, bundled Wire 2.0.0), esptool 4.5.1
(`1.40501.0`) and both Xtensa ESP32-S3 and RISC-V toolchains at
`8.4.0+2021r2-patch5`. The PlatformIO banner retains the generic N8
board name. Check image headers, the linker map and the partition table
for effective settings. The unmodified framework CSV and generic board
with overrides suffice.

```sh
pio run -e normal -j 6
pio run -e provision -j 6
```

Default `pio run` builds only normal. Both builds define
`ARDUINO_USB_CDC_ON_BOOT=1` and `BOARD_HAS_PSRAM`. The Arduino
`qio_opi` SDK detects PSRAM size at boot. Only provision defines
`QMI8658_PROVISION_CALIBRATION`. See the [host tests](../README.md#local-checks).

## Memory allocation

With Arduino-ESP32 2.0.17, `BOARD_HAS_PSRAM` and successful PSRAM
initialization, ordinary `malloc` can use external RAM. The qio_opi SDK
prefers internal memory up to 4096 bytes and external memory above that
threshold. Allocation can fall back to the other heap. For DMA and display
transfer buffers use `heap_caps_malloc(size, MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA)`
and check the result before use.

## Before any device write

These are operator instructions. Obtain explicit approval for the intended
write and use a stable power supply. Keep a known-good normal binary and
its checksum off-device. Verify the port, the target board, the current
boot slot and the partition table. Do not reuse offsets on a different
layout. This board previously booted app0. If OTA has since selected
app1, stop and check the active slot before proceeding.

The examples use the esptool 4.x CLI tested with 4.11.0 during the
board investigation. To use the pinned PlatformIO version (4.5.1),
select the `esptool.py` from package `tool-esptoolpy@1.40501.0` on PATH.
When multiple versions coexist, the unversioned package directory may
contain a different release. Replace
`PORT` with the verified serial port. These inspection commands reset
the board. Use a new local filename for the partition capture.

```sh
esptool.py --chip esp32s3 --port PORT --no-stub flash_id
esptool.py --chip esp32s3 --port PORT --no-stub read_flash 0x8000 0xC00 device-partitions.bin
esptool.py --chip esp32s3 image_info --version 2 .pio/build/normal/firmware.bin
```

Compare SHA-256 of the capture and `.pio/build/normal/partitions.bin`
against the digest above. Stop on any mismatch. Check that firmware.bin
fits in 0x300000 bytes and that the image targets ESP32-S3, 16 MB, 80 MHz.
Do not proceed on a secured or encrypted board without its approved process.

## Application only (preferred)

With approval for app0, close the serial monitor and write just the normal
application. The selected range excludes NVS and OTA metadata.

```sh
esptool.py --chip esp32s3 --port PORT write_flash 0x10000 .pio/build/normal/firmware.bin
esptool.py --chip esp32s3 --port PORT verify_flash 0x10000 .pio/build/normal/firmware.bin
```

## Full upload (separate approval required)

Only for an approved bootloader or layout recovery, first verify that
the board has a protected, restorable backup including calibration and
OTA state. Do not put NVS dumps in the repository. Check the stock
bootloader fits below 0x8000 and the table fits below 0x9000.
After the preflight above, the full command is
`pio run -e normal -t upload --upload-port PORT`. The pinned builder
writes the bootloader at 0x0000, table at 0x8000, 8 KiB boot_app0.bin at
0xE000 and the application at 0x10000. It can reset OTA selection and
make an incompatible installation unbootable. Do not use filesystem
upload or erase targets. There is no need for a full upload on this board.

## Verification and rollback

After an approved upload, monitor Serial at 115200 baud through a reset.
Check 16 MB flash, roughly 8192 KB PSRAM, nonzero free PSRAM and free
heap, the original NVS calibration, successful CTRL9 initialization,
IMU CAL on the LCD and about 1 g at rest. The SDK permits missing PSRAM,
so successful boot alone is insufficient.

Operator checklist for 5–10 cold starts, on every cycle:

- Disconnect all power sources, wait 10–15 seconds and reconnect power.
- Capture `POWERON_RESET (0x1)` on Serial. A USB-triggered reset does
  not confirm a power-on reset.
- Confirm approximately 8 MB PSRAM and nonzero free PSRAM.
- Check that the LCD shows `IMU CAL` and updates near 1 g at rest.

If PSRAM fails or the app boot-loops, stop testing. With explicit rollback
approval, enter ROM download mode (hold BOOT, tap RESET, release BOOT),
recheck the port and table, then repeat the app-only write and verify
with the saved known-good binary. If metadata differs or calibration is
missing, stop and inspect before attempting any separate recovery.
Arduino-ESP32 2.0.17 can erase and reinitialize NVS before setup on
`ESP_ERR_NVS_NO_FREE_PAGES` or `ESP_ERR_NVS_NEW_VERSION_FOUND`.
Avoid booting against a known incompatible NVS partition. The application's
read-only calibration policy cannot prevent that framework fallback.
