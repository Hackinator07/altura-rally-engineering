# First flash by USB — the one place flash size matters

**Owners never need this folder.** It is for building a unit from a blank
board, or for giving an older one-slot unit the updater. After it has been done
once, every unit updates from the FIRMWARE tab with the same single file.

There are two sets. **Pick by the module's flash size. Do not mix them.**

## Step 1 — find the flash size

Either read the last line on the module's metal can:

| Label ends | Flash | Set to use |
|---|---|---|
| `XX0H64` | 8 MB | **8 MB set** |
| `MFN4R8` | 4 MB | **4 MB set** |

or ask the chip (replace `COM3` with the unit's port):

```
esptool --port COM3 flash_id
```

`Detected flash size: 8MB` or `4MB` is the answer. The device ID reads `4017`
for 8 MB and `4016` for 4 MB.

## Step 2 — write the matching set

These are typed at the Windows command line. Open this folder in File Explorer,
click the address bar, type `cmd` and press Enter: a Command Prompt opens
already in this folder. Paste the command for the matching set and press Enter.
Each is one command, on one line.

`esptool` has to be installed on the PC. With Python present, `pip install
esptool` does it once. Without that, the Arduino IDE carries its own copy at
`%LOCALAPPDATA%\Arduino15\packages\esp32\tools\esptool_py\<version>\esptool.exe`;
put that full path in place of the word `esptool`. Close the Arduino IDE's
Serial Monitor first, or the port is busy.

### 8 MB set — four files

```
esptool --chip esp32 --port COM3 --baud 115200 write_flash -z --flash_mode keep --flash_freq keep --flash_size keep 0x1000 bootloader-8MB.bin 0x8000 partitions-8MB.bin 0xe000 boot_app0.bin 0x10000 ../altura-35-M9N-v1.7.2.bin
```

### 4 MB set — five files (the fifth is the updater)

```
esptool --chip esp32 --port COM3 --baud 115200 write_flash -z --flash_mode keep --flash_freq keep --flash_size keep 0x1000 bootloader-4MB.bin 0x8000 partitions-4MB.bin 0xe000 boot_app0.bin 0x10000 ../altura-35-M9N-v1.7.2.bin 0x310000 altura-35-updater-U1.bin
```

| Offset | 8 MB set | 4 MB set |
|---|---|---|
| `0x1000` | `bootloader-8MB.bin` | `bootloader-4MB.bin` |
| `0x8000` | `partitions-8MB.bin` | `partitions-4MB.bin` |
| `0xe000` | `boot_app0.bin` | `boot_app0.bin` |
| `0x10000` | `altura-35-M9N-v1.7.2.bin` | `altura-35-M9N-v1.7.2.bin` |
| `0x310000` | nothing | `altura-35-updater-U1.bin` |

Settings and odometers live at `0x9000` in both layouts and are not written by
either command.

## Step 3 — check it took

Switch the hotspot on (MENU, GPX LOG), join it and open the FIRMWARE tab.

| The tab says | Meaning |
|---|---|
| "It is written to the spare slot…" | 8 MB set, correct |
| "It is saved to the card first…" | 4 MB set with the updater, correct |
| "This unit has one firmware slot… Update it by USB." | 4 MB module without the updater: the `0x310000` file is missing, run the 4 MB command again |
| The unit restarts in a loop and never reaches the splash | 8 MB set on a 4 MB module: run the 4 MB command |

## What is and is not bench-checked (2026-12-27)

- Both sets, with firmware v1.6.0, were written to an 8 MB and a 4 MB unit by
  the first-flash bench tool (same files, same offsets); both verified and
  started. Later versions replace only the firmware file. The 4 MB set with v1.7.0 was
  written to a 4 MB unit by the same tool; the 8 MB set has not been repeated.
  v1.7.2 has not been written to a unit yet.
- The two commands above have **not** been typed as written. Treat the first
  unit flashed with each command as the proof, and check it with step 3.
- The Arduino IDE cannot do the 4 MB set by itself: it has no way to write the
  updater at `0x310000`.
