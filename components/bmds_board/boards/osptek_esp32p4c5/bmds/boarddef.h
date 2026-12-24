/**
 * @file      boarddef.h
 * @copyright Jason Howard. All rights reserved.
 *
 * SPDX-License-Identifier: MIT
 * See LICENSE file in the project root folder for license information.
 *
 * Board definition: OSPTEK ESP32-P4C5-Module dev board (carrier V1.5 + P4C5 core board).
 *
 * Sources: the carrier V1.5 schematic (single sheet, net-label extraction), the EN user
 * guide (2026-09-10), the core-board repo's 88-pin definition, and zhing2006/esp-gbx's
 * bring-up of the same board (flash ID, PSRAM, C5 SDIO pins). Open items are marked
 * (unconfirmed) and close against hardware on our unit — devplan/osptek-p4c5.md. See
 * docs/boards/osptek-esp32p4c5.md for the human-readable reference. Do not include
 * directly; use <bmds/board.h>.
 */

#pragma once

#include <esp_heap_caps.h>

// Included from the end of <bmds/board.h>, after the Board types are defined.

BMDS_NAMESPACE_BEGIN

namespace Detail {

        // Every pad the board connects (devplan/io.md §3.1). GPIO14-19 are the core board's
        // internal SDIO to the ESP32-C5: they reach no carrier pad and nothing else may touch
        // them. Fixed pads are changed only by force; Device pads are claimed by their drivers
        // while they run; Free pads are the user's.
        inline constexpr BoardPin BoardPins[] = {
                {0, BoardPinUse::Free, "Expansion header J4", "XTAL_32K_N alt"},
                {1, BoardPinUse::Free, "Expansion header J4", "XTAL_32K_P alt"},
                {2, BoardPinUse::Free, "Expansion header J4", ""},
                {3, BoardPinUse::Free, "Expansion header J4", ""},
                {4, BoardPinUse::Free, "Front display TE (J3)", "via R3 0R; the 15P port does not use it"},
                {5, BoardPinUse::Free, "Front display reset (J3)",
                 "via R2 0R; 10k pull-up; the 15P port has no reset line"},
                {6, BoardPinUse::Free, "Front touch reset (J3)", "via R9 0R"},
                {7, BoardPinUse::Device, "Main I2C SDA",
                 "10k pull-up; codec, touch, camera (level-shifted), both 15P connectors"},
                {8, BoardPinUse::Device, "Main I2C SCL", "10k pull-up"},
                {9, BoardPinUse::Device, "I2S DOUT (codec DSDIN)", ""},
                {10, BoardPinUse::Device, "I2S WS (codec LRCK)", ""},
                {11, BoardPinUse::Device, "I2S DIN (codec ASDOUT)", ""},
                {12, BoardPinUse::Device, "I2S BCLK (codec SCLK)", ""},
                {13, BoardPinUse::Device, "I2S MCLK", ""},
                {14, BoardPinUse::Fixed, "SDIO D0 to ESP32-C5", "core board internal; no carrier pad"},
                {15, BoardPinUse::Fixed, "SDIO D1 to ESP32-C5", "core board internal; no carrier pad"},
                {16, BoardPinUse::Fixed, "SDIO D2 to ESP32-C5", "core board internal; no carrier pad"},
                {17, BoardPinUse::Fixed, "SDIO D3 to ESP32-C5", "core board internal; no carrier pad"},
                {18, BoardPinUse::Fixed, "SDIO CLK to ESP32-C5", "core board internal; no carrier pad"},
                {19, BoardPinUse::Fixed, "SDIO CMD to ESP32-C5", "core board internal; no carrier pad"},
                {20, BoardPinUse::Free, "Front backlight boost EN (J3)",
                 "SY7200 U2's EN; 10k pull-up; only feeds J3"},
                {21, BoardPinUse::Free, "Front touch interrupt (J3)", "via R6 0R"},
                {22, BoardPinUse::Device, "Touch interrupt (jumper)",
                 "the adapter panel's TP_INT, when jumpered here; optional"},
                {23, BoardPinUse::Device, "Backlight PWM (jumper)",
                 "the adapter panel's LCD_BL, when jumpered here; SY7200's EN/PWM"},
                {24, BoardPinUse::Fixed, "USB-Serial-JTAG D-", "header J2 only; no connector wired"},
                {25, BoardPinUse::Fixed, "USB-Serial-JTAG D+", "header J2 only; no connector wired"},
                {26, BoardPinUse::Free, "Camera reset", "open-drain, 1.8 V domain via Q1; no camera in BMDS yet"},
                {27, BoardPinUse::Free, "Expansion header J2", ""},
                {28, BoardPinUse::Free, "Expansion header J2", ""},
                {29, BoardPinUse::Free, "Expansion header J2", ""},
                {30, BoardPinUse::Free, "Expansion header J2", ""},
                {31, BoardPinUse::Free, "Expansion header J2", ""},
                {32, BoardPinUse::Free, "Expansion header J2", "I3C_SCL alt"},
                {33, BoardPinUse::Free, "Expansion header J2", "I3C_SDA alt"},
                {34, BoardPinUse::Free, "Expansion header J2", "strapping pin"},
                {35, BoardPinUse::Device, "BOOT button",
                 "download strap; K2 pulls it low; 10k pull-up; also the PoE adapter's RMII TXD1"},
                {36, BoardPinUse::Free, "Expansion header J2", "strapping pin; R24 10k pull-up"},
                {37, BoardPinUse::Device, "UART0 TX (console)", "through U10 to the CH343P debug port J7"},
                {38, BoardPinUse::Device, "UART0 RX (console)", "through U10 to the CH343P debug port J7"},
                {39, BoardPinUse::Device, "SD D0", "VDD_IO_5 domain; 10k pull-up"},
                {40, BoardPinUse::Device, "SD D1", "VDD_IO_5 domain; 10k pull-up"},
                {41, BoardPinUse::Device, "SD D2", "VDD_IO_5 domain; 10k pull-up"},
                {42, BoardPinUse::Device, "SD D3", "VDD_IO_5 domain; 10k pull-up"},
                {43, BoardPinUse::Device, "SD CLK", "VDD_IO_5 domain"},
                {44, BoardPinUse::Device, "SD CMD", "VDD_IO_5 domain; 10k pull-up"},
                {45, BoardPinUse::Free, "SD card detect",
                 "slot switch, 10k pull-up; its level with a card in is unconfirmed; unused"},
                {46, BoardPinUse::Free, "Expansion header J2", "VDD_IO_5 domain"},
                {47, BoardPinUse::Free, "Expansion header J2", "VDD_IO_5 domain"},
                {48, BoardPinUse::Free, "Expansion header J2", "VDD_IO_5 domain"},
                {49, BoardPinUse::Free, "Expansion header J2", ""},
                {50, BoardPinUse::Free, "Expansion header J2", ""},
                {51, BoardPinUse::Free, "Expansion header J2", ""},
                {52, BoardPinUse::Free, "Expansion header J2", ""},
                {53, BoardPinUse::Device, "Speaker amp enable", "NS4150B's STD; 10k pull-down"},
                {54, BoardPinUse::Device, "ESP32-C5 reset",
                 "the esp-hosted host's reset line; U10 also drives it for C5 downloads"},
        };

        inline constexpr BoardI2cBus BoardI2cBuses[] = {
                // i2c0: ES8311 (0x18), the panel's touch (0x55, display phase), the camera
                // (0x30, level-shifted through the TXS0102), and both rear 15P connectors.
                // 10k pull-ups on board; 400 kHz, as the vendor's display bring-up runs it.
                {.port = 0,
                 .sda = 7,
                 .scl = 8,
                 .clockHz = 400'000,
                 .purpose = "on-board devices and the 15P connectors"},
        };

        // The panel on the rear 15-pin DSI connector, told by what answers on the bus: the
        // Raspberry Pi 7" display's sequencer MCU at 0x45, or the ST7123 touch at 0x55 (the
        // 4.3" YDP430BT009-V1 kit's; its ST7102 carries the display side). Nothing matching:
        // no display. (The front 30P J3 panel family (YDP400BT001-V4, YDP395BT008-V1) has no
        // published controller or init sequence: not portable yet.)
        inline constexpr BoardPanelChoice Panels[] = {
                // The RPi 7" 800x480 (the owner's display): a TC358762 on the display itself —
                // one DSI lane, and its clock lane stays in high speed (the bridge derives its
                // pixel clock from it). Its power, resets and backlight go through the MCU at
                // 0x45, not the GPIO below. 5 V and GND come from the header jumpers
                // (J4 pins 2/6), see the board doc.
                {BoardPanel::Tc358762, {BoardPanelProbe::Kind::I2cAnswers, 0x45}, 1, 480, true},
                {BoardPanel::St7102, {BoardPanelProbe::Kind::I2cReg16, 0x55, 0x0000, 3}},
        };

        // The other display's touch: the RPi 7" carries an FT5x06-family controller (an FT5406)
        // at 0x38, on the same system bus. The connector carries no interrupt line and its reset
        // is held until the display's own MCU is sequenced: it is polled, and only answers once
        // the panel has started (docs/boards/osptek-esp32p4c5.md).
        inline constexpr BoardTouch TouchChoices[] = {
                {BoardTouchChip::Ft5x06, 0, 0x38, {}},
        };

        inline constexpr Board BoardDefinition = {
                .name = "OSPTek ESP32-P4C5-Module",
                .xtalHz = 40'000'000,              // esptool on a live board
                .flashBytes = 16u * 1024u * 1024u, // Boya NOR, JEDEC 68 40 18 (esp-gbx's read)
                .psramBytes = 32u * 1024u * 1024u, // In-package (ESP32-P4 + 32 MB, AP)
                .memSpaces =
                        {
                                // Indexed by MemSpace. Internal is the L2 RAM, all of it
                                // DMA-capable (olimex_esp32p4_pc's comment holds: the LP RAM and
                                // the TCM stay out).
                                {.heapCaps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT},
                                {.heapCaps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT},
                                {.heapCaps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT},
                                {.heapCaps = MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA | MALLOC_CAP_CACHE_ALIGNED},
                                {.heapCaps = MALLOC_CAP_SPM},
                        },
                .i2c = BoardI2cBuses,
                .expanders = {}, // every control line is a GPIO
                .powerOn = {},   // nothing to switch on: the board's supplies are on from reset
                // No USB connector wired to the USB-Serial/JTAG pads (GPIO24/25 sit on header J2):
                // the console is UART0 through the debug port J7's CH343P. The HS OTG pads
                // (module DP/DM) are auto-muxed by U15: device on the data port J8 while it has
                // VBUS, USB-A host otherwise; BMDS uses no console USB, so the mux stays host-side.
                .usbSerialJtag = false,
                .usbDeviceOnConsole = false,
                .uartConsole = true, // J7's CH343 bridge: the console is this UART, not USB-Serial/JTAG
                .uart = {.port = 0, .tx = 37, .rx = 38},
                .statusLed = {}, // D4/D5 are VIN presence LEDs, not controllable
                // BOOT button (K2); shared with the download strap and the PoE adapter's TXD1.
                .userButton = {.gpio = 35, .activeLow = true},
                .sdCard =
                        {
                                .slot = 0, // Dedicated IOMUX pins
                                .busWidth = 4,
                                .clk = 43,
                                .cmd = 44,
                                .d0 = 39,
                                .d1 = 40,
                                .d2 = 41,
                                .d3 = 42,
                                // The slot switch (R16 10k pull-up) is wired but its level with a
                                // card in is unconfirmed: not used. The card's VDD is fixed +3V3.
                                .cardDetect = {},
                                .powerOn = {},
                                // The SD pads' VDD_IO_5 domain held at 3.3 V through LDO VO4, as on
                                // the Olimex board and in the vendor bring-up (pass-through mode).
                                .ioLdo = 4,
                                .ioLdoMv = 3300,
                                .uhs = false, // no 1.8 V switching on the carrier
                        },
                .display =
                        {
                                .link = BoardDisplayLink::Panel,
                                .i2c = 0, // the touch controller that tells the panel
                                .i2cAddr = 0,
                                .dsiLanes = 2,
                                .laneMbps = 820, // the vendor IDF6 bring-up's rate
                                .phyLdo = 3,
                                .phyLdoMv = 2500,
                                // The 15P connector carries no reset line: the panel takes a
                                // software reset, as the vendor bring-up does.
                                .reset = {},
                                .hasDdc = false,
                                .panels = Panels,
                                // The 4.3" adapter panel's backlight boost (its own SY7200) enables at
                                // its J2's LCD_BL pin, which the carrier does not wire: it needs a
                                // jumper to this header GPIO (docs/boards/osptek-esp32p4c5.md).
                                // Without it the boost's 10k pull-up keeps the panel lit, undimmable.
                                // (The RPi 7" is lit through its sequencer MCU instead.)
                                .backlight = {.gpio = 23},
                                .backlightHz = 25'000, // SY7200's EN/PWM range starts at 20 kHz
                                .backlightPwm = 7,
                                .backlightMin = 10, // unmeasured; refined on hardware
                                .rotation = 0,      // landscape; the 4.3" glass is portrait (probe-check)
                        },
                .usbHost =
                        {
                                .portCount = 1, // USB-A, on the HS OTG controller through U15
                                .hasHub = false,
                                .hubReset = {},
                                .vbusOn = {}, // USB-A's 5 V (MT9700) is on whenever the board is
                        },
                .ethernet = {}, // none on board; the optional PoE adapter's RMII would take the
                                // BOOT button's GPIO35 (TXD1): see docs/boards/osptek-esp32p4c5.md
                // ES8311 playback on one I2S bus; NS4150B amplifier to the MX1.25 speaker J9.
                // The codec's CE is tied low (always powered); its analog supply (ALDO3V3) is
                // always on. The amp's VCC is VIN_5V.
                .audio =
                        {
                                .codec = BoardAudioCodec::Es8311,
                                .i2c = 0,
                                .i2cAddr = 0x18,
                                .mclk = 13,
                                .bclk = 12,
                                .ws = 10,
                                .dout = 9,
                                .din = 11,
                                .powerOn = {},
                                .speakerOn = {.gpio = 53}, // STD; pulled down, so off by default
                        },
                // No serial number of its own: the chip's factory MAC address.
                .serial = chipMacSerial,
                .pins = BoardPins,
                .connectors = {}, // J2/J4's exact pin positions await the board's silkscreen
                .jpegCodecs = 1,
                // The primary is the 4.3" kit's ST7123; its INT pin is not wired by the carrier
                // either: like the backlight, it needs a jumper to GPIO22 (docs/boards/
                // osptek-esp32p4c5.md); without it there is no touch on that panel.
                .touch =
                        {
                                .chip = BoardTouchChip::St712x,
                                .i2c = 0,
                                .address = 0x55,
                                .interrupt = {.gpio = 22, .activeLow = true},
                        },
                .touchChoices = TouchChoices, // the RPi 7"'s polled FT5x06, probed when it is fitted
                // The ESP32-C5 (esp-hosted slave, v2.12.9 preflashed at 0x0) on SDMMC slot 1,
                // 4-bit at 40 MHz. Its SDIO lines are inside the core board on the P4's
                // GPIO14-19 (CLK 18, CMD 19): no carrier pad, no carrier schematic. esp-gbx's
                // bring-up of this exact board runs that mapping plus a reset on GPIO54 —
                // Espressif's own P4+C5 boards' wiring — and it talks to the C5.
                .wifi =
                        {
                                .chip = BoardWifiChip::Hosted,
                                .slot = 1,
                                .busWidth = 4,
                                .maxKhz = 40'000,
                                .clk = 18,
                                .cmd = 19,
                                .d0 = 14,
                                .d1 = 15,
                                .d2 = 16,
                                .d3 = 17,
                                .reset = {.gpio = 54, .activeLow = true},
                                .power = {},   // the C5's supply is fixed; no EN line is known
                                .antenna = {}, // the core board's IPEX-1 is not switchable
                                .chipId = 23,  // ESP32-C5 (esp-hosted's firmware chip id)
                        },
                .power = {}, // mains/USB powered: no gauge, no charger, no battery
                .rtc = {},
                .imu = {},
        };

} // namespace Detail

BMDS_NAMESPACE_END
