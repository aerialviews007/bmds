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
3. **Console + boot-log facts**: console DONE (see 2 for the UART-console wiring). Boot log
   closes the chip facts against esp-gbx. (SD and Wi-Fi moved into the layer-4 driver set.)
4. **BMDS drivers** (branch `port/osptek-p4c5-bmds-drivers`, owner's scope 2026-12-24:
   "SD/MMC, USB host + HID, DSI/HDMI, audio", Wi-Fi via the built-in C5, display = the
   RPi 7" on the carrier's RPi-compatible connector):
   *(HDMI note: the carrier has no HDMI connector — the V1.5 sheet has none. Upstream's HDMI
   path is the LT8912B on other boards (devplan/display.md); on this board the display scope
   resolves to the DSI path below.)*
   - **Wi-Fi through the module's built-in C5**: BMDS speaks esp-hosted itself
     (`bmds_net/wifidevice.cpp`, not the esp_hosted host lib); SDIO pins CLK18 CMD19
     D0-3 14-17, reset GPIO54, slave preflashed 2.12.9. Gate: `wifi` joins an SSID,
     `ping` answers.
     *Emulator-green 2026-12-24* (esp-emu 1.6 `--hosted bridge:` pair + the factory
     2.12.9 C5 image): scan sees the model's AP, WPA3-SAE join completes (give it ~10 s:
     the slave's reconnect state machine retries once), `ping 10.0.2.1` answers ~11 ms.
     Two driver fixes landed on the way: `7014b43` (a board with no C5 EN line must not
     abort HostedLink::start — the module's reset is hard-wired, GPIO54 is the model's
     --hosted-reset-gpio handle) and `5861198` (last CMD53 chunk padded to a whole 512-byte
     block, as esp-hosted's own host does; the byte-mode tail arrived one byte short and
     every RPC timed out at transport_init). `update coprocessor` offers 3.1.0 but 2.12.9
     is the working contract. Full-chain proof on the clean run: DHCP 10.0.2.2/24,
     `ntp: synced to pool.ntp.org` (real time stepped), mDNS answers.
   - **Display = the Raspberry Pi 7" Touch Display** (800x480) on the carrier's rear 15P
     DSI connector (the RPi-compatible FPC): TC358762 bridge + the panel's ATTINY88 power
     sequencer at 0x45 (BMDS `DsiPanelModel.bridge` + `sequencerUp/Down`, already generic),
     touch FT5x06-family 0x38 polled (no INT line), 5V/GND jumpers from the header. Add the
     BoardPanel enum + Models entry (Models static_assert!) and set `.display` in boarddef
     with the 800x480 mode; the 4.3" ST7102 kit stays an optional second panel for
     cross-checking. Emulator: needs the qemu-src-bmds-p4 fork's DSI model (not built yet).
     Gate: `display start` shows the desktop; `display compare` checks pixels; touch moves
     the pointer.
     *Landed 2026-12-24*: the models/bridge/touch code transplanted from the
     `board/osptek-esp32p4c5` lineage (`d926e25` TC358762 bridge + panel + link overrides,
     `2bc37fd` polled FT5x06 + `touchChoices`, `588c16a` six-byte point fix); boarddef gains
     `.display` (probe order: RPi 7" first at `0x45`, ST7102 second), `.touch` +
     `.touchChoices`, pins 22/23 claimed as Device. Gates stay open: emulator DSI model not
     built; bench run is the gate. Smoke boot on `qemu-src-bmds-p4` (16 MB merged image):
     all stages green but `usb` (by design), shell reached; the fork's `esp32p4_panelid`
     slave at `0x55` (reg `0x0000`→3) makes it identify the ST7102 and compute its mode —
     the models run in the emulator; its gate for the RPi 7" is a TC358762+ATTINY model at
     `0x45` in the fork.
     *Updated 2026-12-24*: esp-emu 1.6.0 ships exactly that model — `--i2c-dev 0:0x45
     --i2c-dev 0:0x38` — and `display` then reports `TC358762, 800x480`, mode 45.023 Hz,
     backlight on; touch `FT5x06-class at 0x38` comes up polled. What still blocks pixels:
     the model rejects BMDS's multi-block DSI DMA (`block 48000 vs frame 768000,
     RAW_NUM_CFG`) — multi-block is legal on silicon (the bridge ends frames by pixel
     count), so frame delivery is an esp-emu model gap: upstream issue or bench.
   - **SD/MMC**: 4-bit mount at boot (boarddef `.sdCard` set); gate `mount /sd0/p0 /data`,
     `cfg` leads there.
     *Emulator-green 2026-12-24*: card enumerates EMUSD SDHC 4-bit; the test image must be
     real FAT32 (cluster count >= 65525, SPC=1 — `makefat.py`; a small-cluster image makes
     FatFs report "no FAT") — then automount, read-back, and `/home` relocation all pass.
   - **USB host + HID**: USB-A ports (boarddef `.usbHost`): enumeration, a stick as
     storage, a keyboard/mouse through bmds_input; gate `usb` list + typing on the shell.
     Stage starts (`USB: host 0 started`) but enumeration is not emulatable — esp-emu
     issue #104 (no host-mode OTG device-side model); bench gate. Upstream evidence
     posted 2026-12-24 (comment on #104): `hcd_init` spins at hcd_dwc2.c:434 —
     GINTSTS_CMOD never becomes host — sometimes with an instruction-fetch fault.
     Bench recipe: power the board, plug a keyboard then a mouse into the USB-A;
     expect `USB: 1: vvvv:pppp, full|high speed` then `keyboard` / `mouse, N buttons,
     a wheel`, keys reaching the shell and the pointer on the desktop; `usb` stats:
     `hid_reports` ticks, `rearm_failures`/`unhandled_halts`/`unhandled_hcint` stay 0.
     Boot-protocol mouse decoding (overflow bits, wheel, the Microsoft 5-button
     extension) moved into MouseLayout::decodeBoot with host tests (`input.cpp`).
   - **Audio**: ES8311 (0x18 on i2c0) through the NS4150B auto-direction line (STD 53
     gating); gate `audio test` out of the speaker jack.
     *Emulator-green 2026-12-24*: `--i2c-dev 0:0x18,reg=0xfd=0x83,reg=0xfe=0x11,
     reg=0xff=0x10` + `--i2s-wav f.wav` on the P4 instance: codec reports id 0x8311
     (read-back `audio reg 0xfd` -> 0x83), `dsp0 running at 48000 Hz`, 603 DMA periods
     0 late, and the WAV holds the `audio tone 440 3` as exactly 440 Hz on the L channel
     (32-bit slots, 48k stereo; header only finalized when the instance exits).
     No USB-crash workaround needed if built with a portCount=0 emulator variant —
     see build-emu-usb0 notes; NEVER hex-patch the merged image (breaks the app CRC ->
     bootloader drops to a recovery boot loop).
5. **Update path + docs close-out**: `build update` package, recovery round-trip, every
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

## 6. Bench runbook for the layer-4 gates (build 4)

`devplan/osptek-p4c5-bench-test-plan-layer4.md` — the board-owner guide for the
driver gates, keyed to image `bmds_layer4_flash.bin` (16 MB @0x0, sha256
1680163d…). Dry-run on esp-emu 1.6.0 against the emulator variant of these
bytes (usbHost.portCount=0 source patch, reverted): SD green (auto-mounted
/sd0/p0; note: manual `mount /sd0/p0 …` FAILS by design — never document it as
a step), Wi-Fi green through join+DHCP+NTP+ping (expect the 'not back after 3
tries' retry jitter before the joined line; emulator net is myssid/mypassword,
gateway 10.0.2.1), audio green (codec id 0x8311, 603 periods 0 late, I2S WAV
holds the tone at ~439.8 Hz parsed raw), display+touch IDENTIFY green only
(TC358762 800x480 computed; frames/touch/enumeration stay bench-only).
Emulator Scanout/WindowManager warnings = the DSI model gap, and on silicon
with a panel attached those same lines become a real frame-path fault.

## 7. Layer-5 kernel services: emulator ladders + bench runbook (build 5)

Emulator half (green 2026-12-25, these bytes):
`devplan/osptek-p4c5-kernel-services-test-plan-layer5.md` — esp-emu owns VFS
(incl. symlinks + grep off the SD card), logging, memory spaces (memtest 0
errors), tasks/IPC (kill-%+ trap), device model, network, audio at 440.0 Hz,
and the sz YMODEM export (byte-exact); the fork QEMU owns the display frame
path (full-frame red captured at the TC358762 bridge, 384000/384000 px).

Bench half (run when the module is on the bench):
`devplan/osptek-p4c5-bench-test-plan-layer5.md` — nine gates keyed to the same
image as build 4 (firmware-identical at branch head; sha256 1680163d…). The
headline line is `display compare` passing on the real panel; the export gate
uses `bm-ymodem-get.py` (lrzsz `rz -y` mis-parses BMDS sz's header).
