# Altura 4.3" driver display — first-flash (v1.1.4-43-M9N)

The 4.3" driver display is an **ESP32-S3** (CrowPanel 4.3"), single **4 MB** layout.
It has **no Wi-Fi OTA and no SD-card updater** — USB is the only way to flash it, and
owners re-flash the same way. Use this only to write a blank or recovered board; a
working unit never needs it.

## Critical: ESP32-S3 offsets

The bootloader sits at **0x0** on the ESP32-S3 (it is 0x1000 on the classic ESP32
used by the 3.5"). Writing the S3 bootloader at 0x1000 produces a board that will
not boot.

## The set (all four regions)

| offset   | file                                 | where         | sha256 (first 16) |
|----------|--------------------------------------|---------------|-------------------|
| 0x0      | altura-43-M9N-v1.1.4-bootloader.bin  | this folder   | 9e32220873b34107  |
| 0x8000   | altura-43-M9N-v1.1.4-partitions.bin  | this folder   | aaae2888c5a6a348  |
| 0xe000   | boot_app0.bin                        | this folder*  | f94c5d786a7a8fab  |
| 0x10000  | altura-43-M9N-v1.1.4.bin             | parent folder | cb58d090133f3a63  |

\* `boot_app0.bin` is the stock arduino-esp32 OTA-data initializer, byte-identical to
`../../v1.6.1-35-M9N/first-flash/boot_app0.bin`. Any arduino-esp32 `boot_app0.bin` works.

Partition table (built): `nvs` @0x9000, `otadata` @0xe000, `app0` (3 MB) @0x10000,
`spiffs` (896 KB) @0x310000, `coredump` @0x3f0000. NVS and SPIFFS are not written by
the first-flash and are preserved.

## Flash command (esptool, ESP32-S3)

    esptool --chip esp32s3 --port COMx --baud 115200 write_flash -z \
      --flash_mode keep --flash_freq keep --flash_size keep \
      0x0     altura-43-M9N-v1.1.4-bootloader.bin \
      0x8000  altura-43-M9N-v1.1.4-partitions.bin \
      0xe000  boot_app0.bin \
      0x10000 altura-43-M9N-v1.1.4.bin

`--flash_* keep` uses the 4 MB / 80 MHz values baked into the bootloader header.

## Bench tool

On the build PC this is automated by `D:\Altura\bench_tools\first_flash_43.bat`
(wrapper) → `altura_first_flash_43.ps1`, which pulls the set from
`D:\Altura\bench_tools\fw_43\` and adds: flash-id sanity, a write-protection guard,
duplicate-MAC detection, per-region verify, a SHA256SUMS check, a log file, and a
boot check that watches USB serial for the `[DD43] <version> boot` banner. It refuses
a non-S3 chip (use the 3.5" tool for those). If writes do not stick, run
`check_flash_43.bat` — a CMP-locked chip accepts writes but ignores erase.

Mirrors the 3.5" first-flash set in `../../v1.6.1-35-M9N/first-flash/`.
