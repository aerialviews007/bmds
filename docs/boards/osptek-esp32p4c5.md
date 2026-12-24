# Hardware: OSPTek ESP32-P4C5-Module dev board

The third target board: the OSPTEK (鱼鹰光电) "ESP32P4 模组基础底板" carrier with the
ESP32-P4C5 core board on it. All hardware facts used by code come from the board definition
(`components/bmds_board/boards/osptek_esp32p4c5/bmds/boarddef.h`). This document is the
human-readable reference the board definition is built from. Update both together.

> **Verification status.** Not yet ordered and run: the facts come from the carrier **V1.5**
> schematic (single A4 sheet with a usable text layer; net labels and reference designators
> extracted spatially), the EN user guide (2026-09-10), the core-board repo's 88-pin pin
> definition, and — independently — zhing2006/esp-gbx's bring-up of this exact board, whose
> esptool reads (P4 v3.2, Boya flash `68 40 18`, 32 MB AP PSRAM), C5 SDIO pins, and panel
> init are hardware-confirmed by them. Items marked **(unconfirmed)** still need checking on
> real hardware — first on ours, against esp-gbx's numbers.

## Links

- Product repository (carrier, docs, C5 hosted firmware): <https://github.com/osptek/devboard-esp32p4c5_module>
- Core board (88-pin module, pin definition): <https://github.com/osptek/esp32-p4c5-core-board>
  - `pages/pin-definition_EN.md`: the full 88-pin table. **The core board's own schematic does
    not exist publicly: the C5↔P4 SDIO wiring and the flash/PSRAM rails inside the module are
    undocumented.**
- 4.3" DSI display module (ST7102 + ST7123, MIT example code): <https://github.com/osptek/display-tft-4.3inch-480x800>
  (its name today: the `tft-4.3-480x800-mipi-st7102` the port log named 2026-12-09 is gone). Its
  `vendor_specific_init_default` is a different glass lot's: the stream BMDS ships is the IDF 6.1
  example's for the GX09C lot, byte-checked against esp-gbx's stored copy.
- esp-gbx's board bring-up (facts below cross-checked against it):
  <https://github.com/zhing2006/esp-gbx/blob/main/docs/boards/osptek_p4c5.md>
- Prebuilt C5 slave firmware: `firmware/ESP32-C5_ESP-Hosted_v2.12.9_merged_0x0.bin` in the
  product repository, flashed at `0x0` (flash target switch S1 towards C5, debug port J7).

## SoC: ESP32-P4 + ESP32-C5 (core board, 88 stamp holes)

| Item | Value |
|---|---|
| HP cores | 2× RISC-V, **400 MHz** (v3.2 silicon per esp-gbx: `ESP32P4_REV_MIN_301`, `SELECTS_REV_LESS_V3` off) |
| PSRAM | 32 MB in-package (AP), HEX; 250 MHz at v3.x (esp-gbx's config; factory FW runs 200) |
| Flash | 16 MB, JEDEC `68 40 18` → Boya, QIO 80 MHz **(part number unconfirmed)** |
| Crystal | 40 MHz (esptool read) |
| Wireless | ESP32-C5HF4 (Wi-Fi 6 dual-band, BT5 LE, 802.15.4) on the core board, an esp-hosted slave on SDIO through the P4's GPIO14-19 — inside the module, no carrier pads (esp-gbx's working mapping, Espressif's P4+C5 boards' convention: CLK 18, CMD 19, D0-D3 14-17, reset GPIO54) |
| Antenna | IPEX-1 on the core board (`LAN_OUT`); not switchable |
| RTC_VBAT | module pad 84; the user guide says it must not float (2.3-3.6 V, may take 3.3 V) — the V1.5 carrier shows no rail connected to it **(unconfirmed: check pad 84 on our unit; float risk)** |

## Display: the rear 15-pin "Raspberry Pi compatible" DSI connector (J6)

The connector BMDS drives once the display phase lands (devplan/osptek-p4c5.md). It is
Raspberry-Pi-**cable** compatible (15P 1.0 mm FPC) and carries:
DSI 2 data lanes + clock (the P4's DSI pads), the shared I2C (SDA GPIO7, SCL GPIO8), +3V3 and
GND — **no 5 V on the FPC, no backlight drive, no reset, no TE** (V1.5 sheet, J6 pad column).
The official RPi 7" touchscreen is powered the usual way: its 5 V comes from separate jumper
wires, and the carrier's J4 pins 2/6 are VIN_5V and GND (same header positions as a Pi).
The display phase will drive it through the display's TC358762 DSI→DPI bridge plus its ATTINY
sequencer MCU at I2C `0x45` (native 800×480 / 1 DSI lane, clock lane kept in high speed, the
bridge's own timing generator, power/resets/backlight through the MCU — the legacy Linux path,
not the newer one that colours the clones wrong). Proven P4 prior art consulted:
`kurozz/esp_lcd_rpi_dsi`, GrayTheZebra/RPiDSIDisplay; the sequences were reimplemented
(BMDS is MIT, those are GPL — only the functional register facts carried over). **Not yet seen
on real hardware here.** J6's exact pin order vs the Pi-standard FPC is not documented by OSPi
— continuity-check before first power-up. Touch: FT5x06-family at `0x38` on i2c0 (rev1 teardowns
show an FT5406 on the LCD flex; post-2017 revisions a closer FT5426/FT5316 cousin — the earlier
"Atmel maXTouch" lore confused the ATTINY88 MCU for the touch chip). It is polled (the connector
carries no interrupt) and answers only once the MCU's sequence has released its reset — the
display phase wires it (six-byte points at 0x03, `BoardTouchChip::Ft5x06`).

- Fitted panel (probe: ST7123 firmware version at `0x55` → value 3): **YDP430BT009-V1**, 4.3",
  480×800 portrait, ST7102 display driver + ST7123 touch, through OSPTek's 4.3" adapter board
  (its own SY7200 backlight boost). Init sequence and 820 Mbps 2-lane DSI config: OSPTek's IDF6
  example (MIT); it is vendored into the panel models with the display phase.
- **Jumpers the adapter needs** (its J2 pin row; the carrier does not wire these through J6):
  - `LCD_BL` → header pin carrying **GPIO23** (backlight PWM; without the jumper the boost's 10k
    pull-up keeps the panel at full brightness, undimmable).
  - `TP_INT` → header pin carrying **GPIO22** (touch interrupt; BMDS's ST712x driver is
    interrupt-driven, so without the jumper there is no touch).
- The front 30P J3 connector takes YDP400BT001-V4 (and YDP395BT008-V1 per the guide), with
  reset GPIO5, TE GPIO4, touch INT GPIO21 / RST GPIO6, and the carrier's SY7200 backlight boost
  on GPIO20. **Their driver ICs and init sequences are not published anywhere: not portable
  yet.** Do not plug the 4.3" panel into J3: its 30-pin FPC pinout differs (pin 4 is LEDK on
  the panel, VCI on J3).

## Board Peripherals

| Item | Part / value | Lines |
|---|---|---|
| SD (TF) slot P1 | fixed 3V3, 10k pull-ups | SDMMC1: CLK 43, CMD 44, D0-3 39-42 (VDD_IO_5 domain, LDO VO4 pass-through 3300 mV); detect 45 **(level unconfirmed, unused)** |
| Audio out | ES8311 (0x18) → NS4150B (VCC=5 V) → MX1.25 J9 speaker | I2S: MCLK 13, SCLK 12, LRCK 10, DSDIN 9, ASDOUT 11; amp STD 53 (pulled down) |
| Mic | silicon mic into ES8311 MIC1P/N | (ALDO3V3 via XC6206 from VIN_5V) |
| Buttons | K1 reset (CHIP_PU), K2 BOOT | BOOT = GPIO35 (strapping, 10k pull-up; shared with the optional PoE adapter's RMII TXD1) |
| USB | data port J8 (Type-C, device), debug port J7 (Type-C → CH343P), USB-A host (MT9700 ~1.3 A) | the P4's HS-OTG pads are auto-muxed (TS3USB221): J8 while its VBUS is present, else USB-A host; no USB connector on the Serial/JTAG pads |
| Console | CH343P on J7 | UART0: TX 37, RX 38; DTR/RTS auto-download through RS2233 analog switch U10, S1 selects P4 vs C5 |
| Camera | front J1 24P MIPI-CSI (SC2336/OV2710), rear J5 15P RPi-cable CSI | 2-lane CSI pads; reset GPIO26 (open-drain, 1.8 V domain), I2C 7/8 via TXS0102, fixed 24 MHz MCLK **(not in BMDS yet)** |
| Ethernet | optional PoE adapter (IP101GRI RMII + TPS2378 PD) | TX_EN 33, TXD0 34, TXD1 35 ⚠, RXD0 52, RXD1 47, CRS_DV 51, REF 50, MDC 53, MDIO 52, PHY_RST 36; **GPIO35 clashes with the BOOT button and the strapping: not configured** |
| Power | 2× Type-C 5 V ORed (LM66200) → VIN_5V; TLV62569 buck → +3V3; ALDO3V3, 1V8, 3V0, 1V5 LDO rails | no battery, no charger, no gauge |
| Headers | J2 (front) / J4 (back) 2×17 2.54 mm | 48+ P4 GPIOs (all but 14-19) and 9 C5 GPIOs; TVS-protected. Exact per-pin positions **(unconfirmed from silkscreen)** |

## Pin Map (ESP32-P4 GPIOs)

Mirrors `BoardPins`: Fixed/Device/Free as in the board definition.

| GPIO | Function | Notes |
|---|---|---|
| 0-3 | header | 0/1 are the 32k-crystal alts |
| 4, 5, 6 | front-panel TE, reset, touch reset | only used by J3 panels |
| 7, 8 | main I2C SDA/SCL | codec, touch, camera (shifted), both 15P connectors; 10k pull-ups |
| 9-13 | I2S to ES8311 | DSDIN 9, LRCK 10, ASDOUT 11, SCLK 12, MCLK 13 |
| 14-19 | **SDIO to the C5, module-internal** | D0-D3 14-17, CLK 18, CMD 19; never touch |
| 20, 21 | front backlight EN (SY7200 U2), front touch INT | J3 panels only |
| 22, 23 | touch INT / backlight PWM (jumpers) | from the 4.3" adapter's J2 row |
| 24, 25 | USB-Serial-JTAG D-/D+ | header only, no connector |
| 26 | camera reset | open-drain, 1.8 V pull-up |
| 27-34 | header | 32/33 I3C alts; 34 strapping |
| 35 | BOOT button / download strap | also PoE TXD1 |
| 36 | header | 10k pull-up, strapping |
| 37, 38 | UART0 TX/RX (console) | through U10 to J7's CH343P |
| 39-44 | SD D0-D3, CLK, CMD | VDD_IO_5 domain |
| 45 | SD detect | unused |
| 46-52 | header | 46-48 VDD_IO_5 |
| 53 | speaker amp STD | 10k pull-down |
| 54 | C5 reset (esp-hosted) | U10 also drives it for C5 downloads |

## Gotchas

- **The 15P connector is Pi-cable compatible, not Pi-display compatible**: 3V3 only, no reset/
  BL/TE. Use OSPTek's 4.3" adapter kit with the two jumpers, or accept fixed-on backlight.
- The panel takes a **software reset** (no reset line on J6): the vendor init stream starts
  starting with `01h` in the vendor bring-up.
- The C5's SDIO wiring exists only inside the core board (no schematic). GPIO14-19 are `Fixed`
  to keep every other driver off them. Their correctness stands on esp-gbx's live board, and
  on Espressif's own P4+C5 dev boards' identical numbers.
- The preflashed C5 slave is esp-hosted **v2.12.9** (2.x wire protocol: the `WifiDevice`
  driver's start-up answer applies). BMDS does not rebuild or reflash it (`BMDS_COPROCESSOR`
  empty) until the C5-side pins are confirmed — a wrong coprocessor image would brick Wi-Fi
  on this board.
- Flash is a Boya part: the stock `spi_flash` auto-detect knows it once
  `CONFIG_SPI_FLASH_SUPPORT_BOYA_CHIP=y`; a v1.x-flavored build won't run on this v3.2 chip,
  and a v3.x-flavored build won't run on v1.x boards — the release files' names separate them.
- GPIO54 is both the C5's reset (esp-hosted) and the auto-download line for the C5 (S1 towards
  C5) — harmless: S1's down position only muxes the CH343P.
- The front 30P J3 panel family stays unsupported until a controller/init sequence surfaces.
- RTC_VBAT connection unverified on our unit (see SoC table).

## Development Connection

Debug port **J7** (Type-C, CH343P, `1a86:55d3`), S1 towards P4. Console UART0 at the
repository's 460800. esptool auto-resets (DTR/RTS); manual: hold K2 (BOOT, GPIO35), press K1
(RESET). Flash the recovery/main images over J7 as usual; J8's Type-C is the HS-OTG *device*
port only (no flashing console on it until USB-Serial/JTAG firmware lands there — it isn't
wired there).
