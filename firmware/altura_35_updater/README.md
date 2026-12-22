# Altura 3.5" SD-card updater (UPDATER U1)

A small separate program for 3.5" units whose module has one firmware slot
(4 MB of flash). It lives in a "factory" partition at `0x310000`, after the main
firmware, and is what lets those units take a firmware update from the
FIRMWARE tab like any other unit.

What it does, when the main firmware has saved a new file to the card:

1. checks `/update/new.bin` against the recorded length and SHA-256 (a bad
   file changes nothing);
2. copies the running firmware to `/update/old.bin` and checks the copy;
3. writes the new file in; the ESP32's own image check must pass;
4. restarts into the new firmware.

A new firmware that does not confirm itself within 15 s of running is replaced
by the saved copy. Power lost part-way is picked up again from the recorded
stage on the next start.

The screen shows `ALTURA FIRMWARE UPDATE` with the current step. The card must
stay in the unit throughout; removing it during an install is not a tested
case.

- `altura_35_updater.ino` — the program
- `partitions.csv` — the one-slot layout (main firmware `0x10000`, updater `0x310000`)
- `sha256_small.h` — plain C SHA-256, shared with the main firmware

Build with the ESP32 Dev Module board, Flash Size 4MB. The compiled file is
`../bin/v1.6.1-35-M9N/first-flash/altura-35-updater-U1.bin`. It is written once,
by USB, when a one-slot board is first flashed; firmware updates never replace
it.

GPL-3.0, as the rest of the firmware. See `LICENSE` at the root of this
repository.
