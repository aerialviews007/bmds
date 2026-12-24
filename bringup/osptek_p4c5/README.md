# Bring-up: OSPTek ESP32-P4C5 dev board (phase A — FreeRTOS base)

Standalone ESP-IDF app that proves the bare board before the BMDS layers go on
top (phased port per `devplan/osptek-p4c5.md`): boot, the J7 UART console, the
16 MB flash, the 32 MB PSRAM, and FreeRTOS on both cores.

## Validate on the emulator first (no board needed)

Espressif's official emulator, `esp-emu` (self-contained x86_64 Linux binary —
on Fedora nothing else to install, not even QEMU):

```
# 1. the emulator (hash-check against SHA256SUMS on the release page):
curl -LO https://github.com/espressif/esp-emulator/releases/download/v1.6.0/esp-emu-1.6.0-x86_64-unknown-linux-gnu.tar.gz
curl -LO https://github.com/espressif/esp-emulator/releases/download/v1.6.0/SHA256SUMS
sha256sum -c --ignore-missing SHA256SUMS
tar xzf esp-emu-1.6.0-x86_64-unknown-linux-gnu.tar.gz

# 2. the same image the hardware takes:
curl -LO https://github.com/aerialviews007/bmds/releases/download/bringup-osptek-p4c5-v1/bringup_flash.bin

# 3. boot it:
./esp-emu-1.6.0-x86_64-unknown-linux-gnu/esp-emu \
    --chip esp32p4 --firmware bringup_flash.bin --psram-size 32M
```

The same PASS ladder as the bench run appears on the terminal (expect ~150x
slower than real time: the PSRAM pattern pass takes a couple of minutes, and
the beats print ~15 s apart). `Ctrl-C` ends it. The 32 MB PSRAM the emulator
models is what the image's `CONFIG_SPIRAM_SPEED_250M` reads back — matching
`total=32768 KB` is meaningful, not assumed.

(This is what passes on our CI box; the deeper patched QEMU fork with I2C/DSI
models is internal and not needed for phase A.)

## Flashing (what to download)

The release for this tag carries `bringup_flash.bin`: the complete 16 MB flash
image (bootloader at 0x2000, partition table at 0x8000, app at 0x10000).

Wiring: USB-C to the debug port **J7** alone powers the board; the toggle
switch **S1 towards P4**. Download-mode entry is automatic (DTR/RTS through
U10); if esptool can't connect, hold **K2 (BOOT)** while plugging in, or hold
it through a reset.

From any machine with `esptool` (Fedora: `sudo dnf install esptool`, or
`pipx install esptool`):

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

## Tools you need (Fedora)

- `esptool`: `sudo dnf install esptool` (needs v4.7+ to know the ESP32-C5; if
  Fedora's build is older: `pipx install esptool`).
- USB serial: the debug port's CH343P is handled by the in-kernel `ch343`
  driver (kernel ≥ 6.10, so Fedora 45 as-is — no vendor/out-of-tree driver).
  It appears as `/dev/ttyUSB0`.
- A serial monitor: `sudo dnf install picocom` (`picocom -b 115200 /dev/ttyUSB0`)
  or `screen`/`minicom`. No ESP-IDF needed for any of this.

## ESP32-C5 (Wi-Fi slave) firmware — flash it unless you know it's intact

OSPTek's guide says the module ships with this esp-hosted slave firmware
preflashed; whether YOUR unit still has it is unverifiable until a phase that
talks to the C5 (Wi-Fi bring-up). The factory image is in this repo at
`bringup/osptek_p4c5/firmware/ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin`
(also on the release, and canonical at OSPTek's repo —
<https://github.com/osptek/devboard-esp32p4c5_module/raw/main/firmware/ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin>,
sha256 `a9b2eaec9428ba37fc4aec23f16908462215eecef230e61ffab8b44f81c39a73`).
Rewriting it is always safe: it is the factory content. When in doubt, flash it:

```
# from a clone of this branch (port/osptek-p4c5):
sha256sum bringup/osptek_p4c5/firmware/ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin
```

Put **S1 towards C5**, then:

```
python -m esptool --chip esp32c5 -p /dev/ttyUSB0 -b 460800 \
    --before default_reset --after hard_reset \
    write_flash 0x0 ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin
```

Put **S1 back towards P4** when done. If esptool can't reach a C5 that was
just blanked, hold K2/boot the C5 side way (same button serves the selected
side through U10) or plug while holding.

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
3. `BRINGUP chip: model=18 rev_id=30x cores=2` — model 18 is the ESP32-P4 in
   this IDF's enum; rev_id 3xx is the v3.x silicon the image assumes. A
   `Chip was not found` reset loop here means the rev settings were wrong.
4. `BRINGUP flash: size=16 MB` + `BRINGUP PASS flash` — the 16 MB part
   answered at 80 MHz.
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
