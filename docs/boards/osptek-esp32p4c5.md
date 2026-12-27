# Hardware: OSPTek ESP32-P4C5-Module

The carrier and module pair OSPTek sells as the ESP32-P4C5 dev board. Other boards:
[`README.md`](README.md). All hardware facts used by code come from the board definition
(`components/bmds_board/boards/osptek_esp32p4c5/bmds/boarddef.h`); this document is the human-readable
reference it is built from. Update both together.

> **Verification status.** Facts come from the carrier + module schematic `V1.5` (2026-08-28, one A4
> page, read through its text layer) and the EN user guide of the same date — OSPTek publishes neither
> netlist nor KiCad sources, so where the PDF's text extraction interleaved columns the fact is marked
> **(unconfirmed)**. The ESP32-C5's SDIO link numbers (P4 side CLK 18, CMD 19, D0-D3 14-17) and the
> coprocessor's reported chip id (0x17, the ESP32-C5) were measured on a bench board against its factory
> esp-hosted image (2026-12) and re-checked against a second board design carrying the same module.

## Links

- OSPTek's repository (hardware PDFs, STEP, factory firmware, user guides EN/CN):
  <https://github.com/osptek/devboard-esp32p4c5_module>
  - `docs/ESP32-P4C5-Module_Schematic_V1.5.pdf` (the one-page module + carrier schematic; V1.3 kept too)
  - `docs/ESP32-P4C5-Module_UserGuide_EN_20260910.pdf`
  - `docs/ESP32-P4C5-Module_Carrier_V1.5.step`
  - `firmware/` — the ESP32-C5's factory image: **ESP-Hosted-MCU v2.12.9**, flashed at 0x0.
- ESP32-P4 / ESP32-C5 datasheets and TRM: <https://www.espressif.com/en/products/socs/esp32-p4>

## SoC pair

The module soldered to the carrier carries both silicon, in package:

| Item | Value |
|---|---|
| Main SoC | ESP32-P4, 2× RISC-V HP + 1 LP core, 768 KB L2, TCM. Silicon revision varies by lot: the 2026-12-27 bench module is **v3.2 @ 400 MHz** (ROM banner `esp32p4-eco2-20260108`), so this board's `sdkconfig.defaults` overrides the repo root with `CONFIG_ESP32P4_SELECTS_REV_LESS_V3=n` - a pre-v3-configured bootloader dies silently on v3 silicon (watchdog loop after `entry`, no 2nd-stage banner) |
| Coprocessor | **ESP32-C5** (dual-band 2.4/5 GHz Wi-Fi) — the module also exists in an ESP32-C6 variant; the carrier supports both, BMDS's definition is the C5 one |
| Flash | 16 MB (module's) |
| PSRAM | 32 MB in-package, 200 MHz like the other BMDS P4 boards |
| Crystals | main 40 MHz (bench-confirmed 2026-12-27: esptool reports "Crystal frequency: 40MHz"; the schematic's only explicit X1 24 MHz is the camera module's MCLK oscillator) |
| Serial number | none of its own: `chipMacSerial` |

## Wi-Fi: the module's own ESP32-C5

The C5 sits on the module and talks to the P4 over an SDIO link that is internal to the module: P4 side
SDMMC **slot 1**, CLK **18**, CMD **19**, D0-D3 **14-17** (bench-confirmed against the factory image;
the schematic nets are `SD0_*`). BMDS hosts it exactly as the Tab5 hosts its C6 (`devplan/network.md`):
`BoardWifiChip::Hosted`, chip id **0x17**. The factory image speaks RPC v2 — the same protocol — so a
board boots Wi-Fi with no reflashing; `coprocessor/esp32c5` (built with the main app's `update` target)
keeps it updatable from BMDS.

The module's boot/download strapping (the C5's `IO9`-family boot pins) runs through a mux
(`U10` TS5V330 + `SN74CBTLV3257`) shared with the CH343P's DTR/RTS and P4 GPIO35/54 for factory
flashing; nothing drives the C5's reset or power from the P4, and BMDS's definition leaves both lines
unset (the HostedLink driver skips them).

## Console: UART0 through the CH343P

The board's Type-C (J8) carries the P4's **HS OTG** data through the USB mux, not USB-Serial/JTAG, and
the FS PHY's pads (GPIO24/25) only reach header J2 — so there is no JTAG-USB console. The console is
UART0: TX **37**, RX **38** (`DBG_TX0`/`DBG_RX0` nets) to the CH343P USB-UART bridge at connector J7.
`Board::uartConsole` starts that port at boot and runs the shell on it.

## Display: the rear 15-pin Raspberry-Pi-compatible DSI connector

The carrier's front 30-pin FPC (J5 area) carries OSPTek's own YDP400BT001-V4 480x800 panel (its reset
GPIO5, TE GPIO4, touch reset GPIO6, touch INT GPIO21, its backlight on a SY7200 boost EN GPIO20) —
**not driven by BMDS yet**. The rear 15-pin 1.0 mm FPC (**J6**, Pi-cable compatible) is BMDS's target,
and it shares the same two DSI data pairs and clock pair — one connector at a time.

J6 pin content (V1.5 text layer): the DSI clock pair, DSI D0 and D1 pairs, GNDs, `I2C_SCL_GPIO8` /
`I2C_SDA_GPIO7`, and +3V3. The Raspberry Pi 7" touchscreen wants **5 V** at its connector; the carrier
feeds +3V3 there, so the display needs 5 V jumped from the VIN_5V pins of header J4 to the connector's
power pin **(unconfirmed detail: which pad; check on the bench)**.

The display itself is a Toshiba **TC358762** DSI-to-DPI bridge behind an 800x480 RGB888 panel, with an
ATTINY88 power/backlight controller on I2C (**0x45**, `REG_ID` 0xde revision 1, 0xc3 revision 2 —
read-only; the ports are write-only) driving the bridge's and the LCD's resets through its own GPIO.
BMDS drives it as `BoardPanel::Tc358762` (devplan/display.md for the link): power through the
controller, the bridge's registers as DSI generic long writes (two address bytes then four value bytes,
little end first — the legacy Linux panel driver's sequence, as ESP32-P4 ports verified it), the
backlight as the controller's PWM byte (`display/brightness`). One DSI lane, its own 800x480 timing at
20 MHz pixel clock (the P4's 240 MHz PLL over 12; the Pi firmware's 25.98 MHz no integer divider of
ours reaches; porches 2/46/23, 2/21/7 — verified on another P4 board by Waveshare's port).
**Quirk to watch:** ATTINY-compatible controllers reportedly dislike repeated-start I2C reads; if the
PORTB power wait never passes on a real panel, that is the suspect.

Touch is an FT5x06-family controller at **0x38** on the same I2C, five points, six bytes a point from
register 0x03, no interrupt line on the FPC: `BoardTouchChip::Ft5x06`, polled.

**Another screen on J6** is a defined model, not driver code: an entry in the `Models[]` table of
`components/bmds_drivers/src/dsipanel.cpp` (its timing; either a DCS `init` stream or, behind a bridge,
a `PanelSequencer` — the display's power controller's registers — and its `bridgeInit` generic long
writes), a `BoardPanel` enum value, and a `BoardPanelChoice` in this board's `Panels[]` with the probe
that tells it apart and — when its link differs — its own `lanes` / `laneMbps` (the Pi 7" states its
one lane there). `attach()` probes the choices in order; `Display::start()` sizes the link from the
choice that matched. The front YDP glass, if driven, would arrive exactly this way (its ST7102 stream
and 2-lane 820 Mbps link differ from the Pi display's).

## Storage, audio, and what is not driven yet

- **microSD**: slot 0, 4-bit on the IOMUX pins D0-D3 39-42, CLK 43, CMD 44, card-detect 45 (active low),
  pull-ups to +3V3 (so no UHS), IO domain LDO channel 4 at 3300 mV.
- **Audio**: ES8311 at 0x18 on i2c0 — MCLK 13, BCLK 12, WS 10, DOUT 9, DIN 11 — into an NS4150B
  amplifier enabled by GPIO53 (`speakerOn`).
- **USB**: the Type-C (J8, power + data) and one USB-A go to the single HS OTG port through a TS3USB221
  1:2 mux, with the other USB-A behind an MT9700 power switch for host use. The mux's direction control
  reads as strapped **(unconfirmed)**; BMDS declares no `usbHost` yet — bench item.
- **CSI camera** (24-pin front + a 15-pin Pi-compatible rear), PoE Ethernet adapter (RMII on 48-52 via
  its own adapter), ES8311 mic, and the 2x17 headers J2 (P4 GPIOs 22-34, 46-54, the FS PHY pads, the
  coprocessor's UART) and J4 (GPIO0, 54, the coprocessor's IO 4-6/9/14/15/23-28, +3V3/VIN_5V/GND):
  not driven. J2/J4's mapping is **confirmed 2026-12-27, two ways**: the carrier silkscreen labels every
  header pin directly as `IOx` = that GPIO number, and schematic V1.5's connector symbols do carry the
  full tables (a plain text extraction scrambles the layout, which is why they earlier read as
  unavailable). Confirmed content: **J4** = GND/VIN_5V/+3V3 pins, GPIO0-3, GPIO6-13 (the audio I2S pair
  set and display I2C are therefore broken out - an external I2S DAC taps IO12/IO10/IO9 with power from
  +3V3/GND, no codec-side soldering), GPIO20-23, GPIO54, and the coprocessor's IO nets (marked
  `C6_IOx/C5_IOx`). **J2** = GND/VIN_5V pins, GPIO22-37 (incl. 24/25 = FS PHY pads, 35 BOOT, 36/37
  console), GPIO46-54. The board definition still lists pads rather than a `connectors` table. Note the
  J6 display FPC's exact pin order remains unconfirmed and §5.3's continuity procedure stands.
- **No status LED.** BOOT button: GPIO35 (a boot strapping pin; shared with the download mux).

## Building

```
idf.py -B build-osptek -DBMDS_BOARD=osptek_esp32p4c5 set-target esp32p4
idf.py -B build-osptek build update
```

Flash like any BMDS board (`docs/BUILDING.md`); the C5 needs flashing only to recover or to move to
BMDS's own `coprocessor/esp32c5` image, via the module's own download path (factory procedure, user
guide §flashing — its DTR/RTS auto-mux sits on the CH343P).
