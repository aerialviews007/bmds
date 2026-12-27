/**
 * @file      boarddef.h
 * @copyright Jason Howard. All rights reserved.
 *
 * SPDX-License-Identifier: MIT
 * See LICENSE file in the project root folder for license information.
 *
 * Board definition: OSPTek ESP32-P4C5-Module (the module with its carrier,
 * schematic V1.5, 2026-08-28).
 *
 * Source: docs/ESP32-P4C5-Module_Schematic_V1.5.pdf (the one-page carrier and
 * module schematic, its text layer) and the EN user guide of the same date;
 * the C5's SDIO link numbers (CLK 18, CMD 19, D0-D3 14-17) were measured
 * working against the module's factory esp-hosted image (bench, 2026-12). See
 * docs/boards/osptek-esp32p4c5.md for the caveats (the rear 15-pin
 * Raspberry-Pi-compatible DSI connector, the front panel, the USB mux). Do not
 * include directly; use <bmds/board.h>.
 */

#pragma once

#include <esp_heap_caps.h>

// Included from the end of <bmds/board.h>, after the Board types are defined.

BMDS_NAMESPACE_BEGIN

namespace Detail {

        // Every pad the carrier connects (devplan/io.md §3.1), from the V1.5 schematic. Bench-confirmed
        // 2026-12-27: the silkscreen marks each J2/J4 header pin as IOx = its GPIO number, so header
        // wiring reads off the board. (J6's FPC pin order remains unconfirmed.) The front
        // 30-pin DSI glass and the camera are not driven by BMDS yet: their lines are Free. Fixed
        // pads are changed only by force; Device pads are claimed by their drivers while they run.
        inline constexpr BoardPin BoardPins[] = {
                {0, BoardPinUse::Free, "BOOT strap (header J4)", "10k pull-up; download mode when low at reset"},
                {1, BoardPinUse::Free, "Header J2", ""},
                {2, BoardPinUse::Free, "Header J2", ""},
                {3, BoardPinUse::Free, "Header J2", ""},
                {4, BoardPinUse::Free, "Front DSI panel TE", "the YDP glass; not driven yet"},
                {5, BoardPinUse::Free, "Front DSI panel reset", "the YDP glass; not driven yet"},
                {6, BoardPinUse::Free, "Front touch reset", "the YDP glass; not driven yet"},
                {7, BoardPinUse::Device, "Main I2C SDA", "10k pull-ups; codec, display, the rear DSI connector, CSI"},
                {8, BoardPinUse::Device, "Main I2C SCL", "10k pull-ups"},
                {9, BoardPinUse::Device, "I2S DOUT (codec DSDIN)", ""},
                {10, BoardPinUse::Device, "I2S WS (codec LRCK)", ""},
                {11, BoardPinUse::Device, "I2S DIN (codec ASDOUT)", ""},
                {12, BoardPinUse::Device, "I2S BCLK (codec SCLK)", ""},
                {13, BoardPinUse::Device, "I2S MCLK", ""},
                {14, BoardPinUse::Device, "ESP32-C5 SDIO D0", "the module's own link"},
                {15, BoardPinUse::Device, "ESP32-C5 SDIO D1", "the module's own link"},
                {16, BoardPinUse::Device, "ESP32-C5 SDIO D2", "the module's own link"},
                {17, BoardPinUse::Device, "ESP32-C5 SDIO D3", "the module's own link"},
                {18, BoardPinUse::Device, "ESP32-C5 SDIO CLK", "the module's own link"},
                {19, BoardPinUse::Device, "ESP32-C5 SDIO CMD", "the module's own link"},
                {20, BoardPinUse::Free, "Front backlight boost EN", "the YDP glass; not driven yet"},
                {21, BoardPinUse::Free, "Front touch interrupt", "the YDP glass; not driven yet"},
                {22, BoardPinUse::Free, "Header J2", ""},
                {23, BoardPinUse::Free, "Header J2", ""},
                {24, BoardPinUse::Fixed, "USB FS PHY D-", "brought to J2 only; USB is on the HS PHY"},
                {25, BoardPinUse::Fixed, "USB FS PHY D+", "brought to J2 only; USB is on the HS PHY"},
                {26, BoardPinUse::Free, "CSI camera reset", "the camera; not driven"},
                {27, BoardPinUse::Free, "Header J2", ""},
                {28, BoardPinUse::Free, "Header J2", ""},
                {29, BoardPinUse::Free, "Header J2", ""},
                {30, BoardPinUse::Free, "Header J2", ""},
                {31, BoardPinUse::Free, "Header J2", ""},
                {32, BoardPinUse::Free, "Header J2", ""},
                {33, BoardPinUse::Free, "Header J2", ""},
                {34, BoardPinUse::Free, "Header J2", ""},
                {35, BoardPinUse::Device, "BOOT button", "10k pull-up; the button pulls it low; a boot strapping pin"},
                {36, BoardPinUse::Free, "Coprocessor download UART (muxed)", "the module's C6/C5 U0TXD path"},
                {37, BoardPinUse::Device, "Console UART0 TX", "to the CH343P, 10k series"},
                {38, BoardPinUse::Device, "Console UART0 RX", "to the CH343P"},
                {39, BoardPinUse::Device, "SD D0", "10k pull-up to +3V3"},
                {40, BoardPinUse::Device, "SD D1", "10k pull-up to +3V3"},
                {41, BoardPinUse::Device, "SD D2", "10k pull-up to +3V3"},
                {42, BoardPinUse::Device, "SD D3", "10k pull-up to +3V3"},
                {43, BoardPinUse::Device, "SD CLK", ""},
                {44, BoardPinUse::Device, "SD CMD", "10k pull-up to +3V3"},
                {45, BoardPinUse::Device, "SD card detect", "active low; low with a card in"},
                {46, BoardPinUse::Free, "Header J2", ""},
                {47, BoardPinUse::Free, "Header J2", ""},
                {48, BoardPinUse::Free, "Header J2", ""},
                {49, BoardPinUse::Free, "Header J2", ""},
                {50, BoardPinUse::Free, "Header J2", ""},
                {51, BoardPinUse::Free, "Header J2", ""},
                {52, BoardPinUse::Free, "Header J2", ""},
                {53, BoardPinUse::Device, "Speaker amplifier enable (NS4150B)", ""},
                {54, BoardPinUse::Free, "Coprocessor boot strap (muxed)", "the module's C6/C5 boot path"},
        };

        inline constexpr BoardI2cBus BoardI2cBuses[] = {
                // i2c0: ES8311 (0x18), the display's power controller (0x45) and touch (0x38) on
                // the rear DSI connector, the CSI camera's I2C through a level shifter.
                // 10k pull-ups on board.
                {.port = 0, .sda = 7, .scl = 8, .clockHz = 400'000, .purpose = "on-board devices"},
        };

        // The rear 15-pin Raspberry-Pi-compatible DSI connector (FPC J6): the two DSI data pairs,
        // the clock pair, the I2C above, and power. It drives the Raspberry Pi 7" touchscreen
        // (its TC358762 bridge and ATTINY power controller): probed by that controller answering.
        // Another screen for this connector: its model in dsipanel.cpp (timing, bridge registers
        // or DCS stream, power sequencer), a BoardPanel value, and a choice here with its probe
        // and — when its link differs — its own lanes and laneMbps.
        inline constexpr BoardPanelChoice Panels[] = {
                {BoardPanel::Tc358762,
                 {BoardPanelProbe::Kind::I2cAnswers, 0x45, 0, 0},
                 1 /* the bridge takes one data lane */},
        };

        inline constexpr Board BoardDefinition = {
                .name = "OSPTek ESP32-P4C5-Module",
                .xtalHz = 40'000'000,              // the module's main crystal (its X1 24 MHz is the camera's MCLK)
                .flashBytes = 16u * 1024u * 1024u, // in-package (ESP32-P4)
                .psramBytes = 32u * 1024u * 1024u, // in-package
                .memSpaces =
                        {
                                // As the other ESP32-P4 boards (olimex_esp32p4_pc).
                                {.heapCaps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT},
                                {.heapCaps = MALLOC_CAP_INTERNAL | MALLOC_CAP_DMA | MALLOC_CAP_8BIT},
                                {.heapCaps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT},
                                {.heapCaps = MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA | MALLOC_CAP_CACHE_ALIGNED},
                                {.heapCaps = MALLOC_CAP_SPM},
                        },
                .i2c = BoardI2cBuses,
                .expanders = {}, // every control line is a GPIO
                .powerOn = {},   // the supplies are on from reset; the display's come up through its controller
                // No USB-Serial/JTAG: the Type-C's data is the HS OTG controller through a mux,
                // and the FS PHY's pads only reach header J2. The console is UART0 on the CH343P.
                .usbSerialJtag = false,
                .usbDeviceOnConsole = false,
                .uartConsole = true,
                .uart = {.port = 0, .tx = 37, .rx = 38},
                // The BOOT button (through the download mux); a boot strapping pin, so its own
                // state at reset matters.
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
                                .cardDetect = {.gpio = 45, .activeLow = true},
                                .powerOn = {}, // VDD straight from +3V3
                                .ioLdo = 4,
                                .ioLdoMv = 3300,
                                .uhs = false, // the pull-ups sit on +3V3: 1.8 V signalling would fight them
                        },
                .display =
                        {
                                .link = BoardDisplayLink::Panel,
                                .i2c = 0, // the display's power controller and touch sit on the main bus
                                .i2cAddr = 0,
                                .dsiLanes = 1, // the Pi display's bridge takes one lane
                                .laneMbps = 0, // the panel's
                                .phyLdo = 3,
                                .phyLdoMv = 2500,
                                .reset = {}, // no line on the carrier; the display's controller holds its own
                                .hasDdc = false,
                                .panels = Panels,
                        },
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
                                .powerOn = {},             // its LDO is always up
                                .speakerOn = {.gpio = 53}, // the NS4150B's enable
                        },
                // No serial number of its own: the chip's factory MAC address.
                .serial = chipMacSerial,
                .pins = BoardPins,
                .connectors = {}, // J2 and J4 are 2x17 headers; their map is in docs/boards/osptek-esp32p4c5.md
                // The ESP32-P4's JPEG codec (TRM: JPEG Codec): baseline decoding and encoding.
                .jpegCodecs = 1,
                .touch =
                        {
                                .chip = BoardTouchChip::Ft5x06,
                                .i2c = 0,
                                .address = 0x38,
                                .interrupt = {}, // the Pi display's FPC carries no interrupt line: polled
                                .maxX = 800,     // the 7" display's glass: the FT5x06 reports its
                                .maxY = 480,     // coordinates in native pixels, has no range registers
                        },
                .wifi =
                        {
                                .chip = BoardWifiChip::Hosted,
                                .slot = 1,
                                .busWidth = 4,
                                .maxKhz = 40'000,
                                // The module's own P4-to-C5 SDIO link; measured on the bench
                                // against the factory esp-hosted image (2026-12).
                                .clk = 18,
                                .cmd = 19,
                                .d0 = 14,
                                .d1 = 15,
                                .d2 = 16,
                                .d3 = 17,
                                .reset = {}, // the C5's enable is the module's own; nothing drives it from the P4
                                .power = {},
                                // The coprocessor's chip as ESP-IDF numbers it: the ESP32-C5. Seen
                                // from the module's factory firmware on the bench (0x17).
                                .chipId = 0x17,
                        },
        };

} // namespace Detail

BMDS_NAMESPACE_END
