# Port: OSPTek ESP32-P4C5-Module dev board

The third board: the OSPTEK "ESP32P4 模组基础底板" carrier (V1.5) with the ESP32-P4C5 core
board (ESP32-P4 + 32 MB PSRAM + 16 MB flash, ESP32-C5 esp-hosted slave inside). Hardware facts:
[`../docs/boards/osptek-esp32p4c5.md`](../docs/boards/osptek-esp32p4c5.md).

This port runs in gated layers, bottom-up against the architecture diagram
([`../docs/ARCHITECTURE.md`](../docs/ARCHITECTURE.md)). A layer closes only when both its
emulator run and the owner's bench run pass; the bench is the gate the emulator can't open.

## 1. Goal

- `BMDS_BOARD=osptek_esp32p4c5` builds recovery + main + an update package (prefix
  `osptek_esp32p4c5-`, v3 chip settings) and boots to the desktop on the 4.3" panel, with
  Wi-Fi through the preflashed C5, SD, audio, and USB-A host.
- Nothing in the board doc claimed that is not cited; **(unconfirmed)** items close against
  hardware on the owner's unit.

## 2. Layers and gates

1. **FreeRTOS base — standalone proof** *(done; emulator-green, bench PENDING)*:
   `bringup/osptek_p4c5/` — its own ESP-IDF project flashed as one 16 MB image (release
   `bringup-osptek-p4c5-v1`): boot, J7 UART0 console, chip v3.x, 16 MB flash, 32 MB PSRAM
   pattern-verified, pinned heartbeats on both cores. Passes under esp-emu 1.6.0 and the
   internal patched QEMU fork. **Gate: the owner's bench run showing `PASS freertos`.**
   The C5 factory esp-hosted image is vendored under `bringup/osptek_p4c5/firmware/` with
   flash instructions (preflash status of a given unit is unverifiable until layer 5).
2. **Board definition + bmds_core** *(this change)*: `boards/osptek_esp32p4c5/` (boarddef.h,
   sdkconfig.defaults), Kconfig entry, release prefix, empty `BMDS_COPROCESSOR`, docs. Console
   only: the DSI panels are layer 4. Checks: recovery + main compile clean, host unit tests,
   and the main image booting to the console/Loader stage in the emulator.
   **Gate: the owner bench-flashing this image and the boot log reaching Loader/healthy.**
   (The interactive shell waits on layer 3's UART console — the UsbSerialConsole stage
   cannot bind the CH343P.) Done in `60c6803`: bmds_io's `io/uartN` console (devplan/io.md
   §11.1) is the terminal — `Board::uartConsole` starts the board's UART as `io/uart0`
   (`/dev/ttyS0`) at the io stage and the boot shell binds it through
   `Io::uartPortConsole()`. Emulator: Stages console/shell/healthy pass, only 'usb' fails;
   help/stats/Ctrl-C round-trip over the serial. Release `bmds-base-osptek-p4c5-v2`.)
3. **Console + power-up + storage + network bring-up**: the console part is done (see 2).
   Boot log closes the chip facts against esp-gbx; SD mount
   at 4-bit; Wi-Fi on the C5 (esp-hosted 2.x: CLK 18, CMD 19, D0-3 14-17, reset 54).
4. **Display**: the 4.3" ST7102 kit on J6 first (2 lanes 820 Mbps, software reset, backlight +
   touch-INT jumpers to GPIO23/22), then the RPi 7" (TC358762 bridge + MCU sequencer, FT5x06
   polled). Touch ST712x at 0x55; identify what answers at `0x28` on i2c0.
5. **Audio + USB-A host**: ES8311 through NS4150B (STD 53 gating), USB-A enumeration with a stick.
6. **Update path + docs close-out**: `build update` package, recovery round-trip, every
   **(unconfirmed)** closed or honestly marked.

## 3. Open items carried in the board doc

Core-board internals (C5 SDIO inside the module, flash part, RTC_VBAT pad 84), SD detect
level, J2/J4 silkscreen positions, backlight dimming floor, and the mystery `0x28` I2C device.
Each closes at the layer named above, against the owner's unit, cross-checked against
esp-gbx's live-board reads.

## 4. Not now

Front 30P J3 panel family (undocumented controller — ask OSPTek); camera (no CSI/ISP stack in
BMDS); the optional PoE adapter (GPIO35 collides with BOOT — the board owner's choice); a
rebuilt C5 coprocessor image (the factory 2.12.9 slave is the contract until the module-internal
SDIO lines close).
