# Bring-up: OSPTek ESP32-P4C5 dev board (phase A — FreeRTOS base)

Standalone ESP-IDF app that proves the bare board before the BMDS layers go on
top (phased port per `devplan/osptek-p4c5.md`): boot, the J7 UART console, the
16 MB flash, the 32 MB PSRAM, and FreeRTOS on both cores.

## Flashing (what to download)

The release for this tag carries `bringup_flash.bin`: the complete 16 MB flash
image (bootloader at 0x2000, partition table at 0x8000, app at 0x10000).

Wiring: USB-C to the debug port **J7** alone powers the board; the toggle
switch **S1 towards P4**. Download-mode entry is automatic (DTR/RTS through
U10); if esptool can't connect, hold **K2 (BOOT)** while plugging in, or hold
it through a reset.

From any machine with `esptool` (pip install esptool):

```
python -m esptool --chip esp32p4 -p /dev/ttyUSB0 -b 460800 \
    --before default_reset --after hard_reset \
    write_flash 0x0 bringup_flash.bin
```

(`/dev/ttyUSB0` on Linux from the CH343P; adjust for your OS. Writing at 0x0
replaces the factory demo app — the ESP32-C5 slave firmware lives in the C5's
own flash and is not touched.)

Equivalent component-wise flash (same content, matches `build/flash_args`):

```
python -m esptool --chip esp32p4 -p /dev/ttyUSB0 -b 460800 write_flash \
    0x2000 bootloader.bin 0x8000 partition-table.bin 0x10000 bmds_bringup_p4c5.bin
```

## Building it yourself

ESP-IDF v6.2-dev (the revision BMDS pins, `~/esp/esp-idf`):

```
. $IDF_PATH/export.sh
idf.py -B build set-target esp32p4
idf.py -B build build
idf.py -B build -p /dev/ttyUSB0 flash monitor   # monitor at 115200
```

## Test procedure (what "works" means)

Open the console at **115200** (esptool's monitor, `idf.py monitor`, or
picocom). Power-cycle with K2 released. Expect, in order:

1. Boot ROM banner — a line naming `ESP32-P4` with a `v3.x` revision string —
   then the IDF secondary bootloader — at WARN level on this layout, so it is
   short. No `flash read err` / download-mode loop.
2. `BRINGUP osptek_p4c5 phase A: <build date>` — the app reached `app_main`.
3. `BRINGUP chip: model=12 rev_id=30x cores=2` — model 12 is the ESP32-P4;
   rev_id 3xx is the v3.x silicon the image assumes. A `Chip was not found`
   reset loop here means the rev settings were wrong for the chip.
4. `BRINGUP flash: size=16 MB` + `BRINGUP PASS flash` — the Boya 16 MB part
   answered at QIO/DIO 80 MHz.
5. `BRINGUP psram: total=32...` — the in-package 32 MB PSRAM was found at
   250 MHz (v3.x-only rate). Then 16 MB of it is pattern-written and verified:
   takes a few seconds. `BRINGUP PASS psram (16 MB written and verified)` —
   any `FAIL psram pattern` line names the first bad offset.
6. `BRINGUP heap: internal free=... psram free=...` — the memory spaces BMDS
   will allocate from.
7. Two interleaved heartbeat lines forever:
   `BRINGUP beat core0 core=0 n=...` and `BRINGUP beat core1 core=1 n=...` —
   both RISC-V cores schedule, the tick runs at 1 kHz.
   `BRINGUP PASS freertos` precedes them.

Any missing step localizes the failure: no ROM banner → J7/S1/wiring; ROM but
no app → flash; chip/PSRAM FAIL → sdkconfig vs silicon; one core's beat
missing → SMP not up.
