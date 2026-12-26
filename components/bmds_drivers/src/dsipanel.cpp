/**
 * @file      dsipanel.cpp
 * @copyright Jason Howard. All rights reserved.
 *
 * SPDX-License-Identifier: MIT
 * See LICENSE file in the project root folder for license information.
 *
 * The MIPI-DSI panels (devplan/tab5.md §3.4): their models (the vendors' command sequences,
 * M5Stack's for the Tab5's three) and the board's panel as a display link.
 */

#include <bmds/boardlines.h>
#include <bmds/dsipanel.h>
#include <bmds/i2cbus.h>
#include <bmds/log.h>
#include <bmds/scanout.h>
#include <bmds/staticobject.h>
#include <bmds/sysconf.h>
#include <bmds/systempwm.h>
#include <bmds/task.h>

BMDS_NAMESPACE_BEGIN

namespace {

        constexpr uint8_t Pause = DsiPanelModel::Pause;

        // Every panel's first: a software reset (DCS 01h) and the 120 ms it takes, so a panel set
        // up before (a restart, the scan started again) begins as at power-on. Then each model's.
        constexpr uint8_t SoftReset[] = {0, 0x01, Pause, 12};

        // ILI9881C (the Tab5's 2025 panel; M5Stack's sequence, esp_lcd_ili9881c.c). Its driver sends
        // MADCTL and COLMOD first: 24 bits a pixel here.
        constexpr uint8_t Ili9881cInit[] = {
                1,    0x36, 0x00, 1,     0x3a, 0x77, 3,    0xff,  0x98, 0x81, 0x01, 1,    0xb7, 0x03, 3,    0xff, 0x98,
                0x81, 0x03, 1,    0x01,  0x00, 1,    0x02, 0x00,  1,    0x03, 0x73, 1,    0x04, 0x00, 1,    0x05, 0x00,
                1,    0x06, 0x08, 1,     0x07, 0x00, 1,    0x08,  0x00, 1,    0x09, 0x1b, 1,    0x0a, 0x01, 1,    0x0b,
                0x01, 1,    0x0c, 0x0d,  1,    0x0d, 0x01, 1,     0x0e, 0x01, 1,    0x0f, 0x26, 1,    0x10, 0x26, 1,
                0x11, 0x00, 1,    0x12,  0x00, 1,    0x13, 0x02,  1,    0x14, 0x00, 1,    0x15, 0x00, 1,    0x16, 0x00,
                1,    0x17, 0x00, 1,     0x18, 0x00, 1,    0x19,  0x00, 1,    0x1a, 0x00, 1,    0x1b, 0x00, 1,    0x1c,
                0x00, 1,    0x1d, 0x00,  1,    0x1e, 0x40, 1,     0x1f, 0x00, 1,    0x20, 0x06, 1,    0x21, 0x01, 1,
                0x22, 0x00, 1,    0x23,  0x00, 1,    0x24, 0x00,  1,    0x25, 0x00, 1,    0x26, 0x00, 1,    0x27, 0x00,
                1,    0x28, 0x33, 1,     0x29, 0x03, 1,    0x2a,  0x00, 1,    0x2b, 0x00, 1,    0x2c, 0x00, 1,    0x2d,
                0x00, 1,    0x2e, 0x00,  1,    0x2f, 0x00, 1,     0x30, 0x00, 1,    0x31, 0x00, 1,    0x32, 0x00, 1,
                0x33, 0x00, 1,    0x34,  0x00, 1,    0x35, 0x00,  1,    0x36, 0x00, 1,    0x37, 0x00, 1,    0x38, 0x00,
                1,    0x39, 0x00, 1,     0x3a, 0x00, 1,    0x3b,  0x00, 1,    0x3c, 0x00, 1,    0x3d, 0x00, 1,    0x3e,
                0x00, 1,    0x3f, 0x00,  1,    0x40, 0x00, 1,     0x41, 0x00, 1,    0x42, 0x00, 1,    0x43, 0x00, 1,
                0x44, 0x00, 1,    0x50,  0x01, 1,    0x51, 0x23,  1,    0x52, 0x45, 1,    0x53, 0x67, 1,    0x54, 0x89,
                1,    0x55, 0xab, 1,     0x56, 0x01, 1,    0x57,  0x23, 1,    0x58, 0x45, 1,    0x59, 0x67, 1,    0x5a,
                0x89, 1,    0x5b, 0xab,  1,    0x5c, 0xcd, 1,     0x5d, 0xef, 1,    0x5e, 0x11, 1,    0x5f, 0x02, 1,
                0x60, 0x00, 1,    0x61,  0x07, 1,    0x62, 0x06,  1,    0x63, 0x0e, 1,    0x64, 0x0f, 1,    0x65, 0x0c,
                1,    0x66, 0x0d, 1,     0x67, 0x02, 1,    0x68,  0x02, 1,    0x69, 0x02, 1,    0x6a, 0x02, 1,    0x6b,
                0x02, 1,    0x6c, 0x02,  1,    0x6d, 0x02, 1,     0x6e, 0x02, 1,    0x6f, 0x02, 1,    0x70, 0x02, 1,
                0x71, 0x02, 1,    0x72,  0x02, 1,    0x73, 0x05,  1,    0x74, 0x01, 1,    0x75, 0x02, 1,    0x76, 0x00,
                1,    0x77, 0x07, 1,     0x78, 0x06, 1,    0x79,  0x0e, 1,    0x7a, 0x0f, 1,    0x7b, 0x0c, 1,    0x7c,
                0x0d, 1,    0x7d, 0x02,  1,    0x7e, 0x02, 1,     0x7f, 0x02, 1,    0x80, 0x02, 1,    0x81, 0x02, 1,
                0x82, 0x02, 1,    0x83,  0x02, 1,    0x84, 0x02,  1,    0x85, 0x02, 1,    0x86, 0x02, 1,    0x87, 0x02,
                1,    0x88, 0x02, 1,     0x89, 0x05, 1,    0x8a,  0x01, 3,    0xff, 0x98, 0x81, 0x04, 1,    0x38, 0x01,
                1,    0x39, 0x00, 1,     0x6c, 0x15, 1,    0x6e,  0x1a, 1,    0x6f, 0x25, 1,    0x3a, 0xa4, 1,    0x8d,
                0x20, 1,    0x87, 0xba,  1,    0x3b, 0x98, 3,     0xff, 0x98, 0x81, 0x01, 1,    0x22, 0x0a, 1,    0x31,
                0x00, 1,    0x50, 0x6b,  1,    0x51, 0x66, 1,     0x53, 0x73, 1,    0x55, 0x8b, 1,    0x60, 0x1b, 1,
                0x61, 0x01, 1,    0x62,  0x0c, 1,    0x63, 0x00,  1,    0xa0, 0x00, 1,    0xa1, 0x15, 1,    0xa2, 0x1f,
                1,    0xa3, 0x13, 1,     0xa4, 0x11, 1,    0xa5,  0x21, 1,    0xa6, 0x17, 1,    0xa7, 0x1b, 1,    0xa8,
                0x6b, 1,    0xa9, 0x1e,  1,    0xaa, 0x2b, 1,     0xab, 0x5d, 1,    0xac, 0x19, 1,    0xad, 0x14, 1,
                0xae, 0x4b, 1,    0xaf,  0x1d, 1,    0xb0, 0x27,  1,    0xb1, 0x49, 1,    0xb2, 0x5d, 1,    0xb3, 0x39,
                1,    0xc0, 0x00, 1,     0xc1, 0x01, 1,    0xc2,  0x0c, 1,    0xc3, 0x11, 1,    0xc4, 0x15, 1,    0xc5,
                0x28, 1,    0xc6, 0x1b,  1,    0xc7, 0x1c, 1,     0xc8, 0x62, 1,    0xc9, 0x1c, 1,    0xca, 0x29, 1,
                0xcb, 0x60, 1,    0xcc,  0x16, 1,    0xcd, 0x17,  1,    0xce, 0x4a, 1,    0xcf, 0x23, 1,    0xd0, 0x24,
                1,    0xd1, 0x4f, 1,     0xd2, 0x5f, 1,    0xd3,  0x39, 3,    0xff, 0x98, 0x81, 0x00, 0,    0x35, 0,
                0xfe, 0,    0x11, Pause, 12,   0,    0x29, Pause, 2,
        };

        // ST7123 (the Tab5's late-2025 panel; M5Stack's esp_lcd_st7123.c). Two of its commands are
        // said to be a byte longer than listed (the vendor's driver reads past them): sent as listed.
        // MADCTL and COLMOD first, as its driver.
        constexpr uint8_t St7123Init[] =
                {
                        1,    0x36, 0x00,  1,    0x3a, 0x77, 3,    0x60, 0x71, 0x23, 0xa2,  3,    0x60, 0x71, 0x23,
                        0xa3, 3,    0x60,  0x71, 0x23, 0xa4, 1,    0xa4, 0x31, 6,    0xd7,  0x10, 0x0a, 0x10, 0x2a,
                        0x80, 0x80, 7,     0x90, 0x71, 0x23, 0x5a, 0x20, 0x24, 0x09, 0x09,  39,   0xa3, 0x80, 0x01,
                        0x88, 0x30, 0x05,  0x00, 0x00, 0x00, 0x00, 0x00, 0x46, 0x00, 0x00,  0x1e, 0x5c, 0x1e, 0x80,
                        0x00, 0x4f, 0x05,  0x00, 0x00, 0x00, 0x00, 0x00, 0x46, 0x00, 0x00,  0x1e, 0x5c, 0x1e, 0x80,
                        0x00, 0x6f, 0x58,  0x00, 0x00, 0x00, 0xff, // the vendor says 40 bytes, lists 39
                        55,   0xa6, 0x03,  0x00, 0x24, 0x55, 0x36, 0x00, 0x39, 0x00, 0x6e,  0x6e, 0x91, 0xff, 0x00,
                        0x24, 0x55, 0x38,  0x00, 0x37, 0x00, 0x6e, 0x6e, 0x91, 0xff, 0x00,  0x24, 0x11, 0x00, 0x00,
                        0x00, 0x00, 0x6e,  0x6e, 0x91, 0xff, 0x00, 0xec, 0x11, 0x00, 0x03,  0x00, 0x03, 0x6e, 0x6e,
                        0xff, 0xff, 0x00,  0x08, 0x80, 0x08, 0x80, 0x06, 0x00, 0x00, 0x00,  0x00, 60,   0xa7, 0x19,
                        0x19, 0x80, 0x64,  0x40, 0x07, 0x16, 0x40, 0x00, 0x44, 0x03, 0x6e,  0x6e, 0x91, 0xff, 0x08,
                        0x80, 0x64, 0x40,  0x25, 0x34, 0x40, 0x00, 0x02, 0x01, 0x6e, 0x6e,  0x91, 0xff, 0x08, 0x80,
                        0x64, 0x40, 0x00,  0x00, 0x40, 0x00, 0x00, 0x00, 0x6e, 0x6e, 0x91,  0xff, 0x08, 0x80, 0x64,
                        0x40, 0x00, 0x00,  0x00, 0x00, 0x20, 0x00, 0x6e, 0x6e, 0x84, 0xff,  0x08, 0x80, 0x44, 44,
                        0xac, 0x03, 0x19,  0x19, 0x18, 0x18, 0x06, 0x13, 0x13, 0x11, 0x11,  0x08, 0x08, 0x0a, 0x0a,
                        0x1c, 0x1c, 0x07,  0x07, 0x00, 0x00, 0x02, 0x02, 0x01, 0x19, 0x19,  0x18, 0x18, 0x06, 0x12,
                        0x12, 0x10, 0x10,  0x09, 0x09, 0x0b, 0x0b, 0x1c, 0x1c, 0x07, 0x07,  0x03, 0x03, 0x01, 0x01,
                        25,   0xad, 0xf0,  0x00, 0x46, 0x00, 0x03, 0x50, 0x50, 0xff, 0xff,  0xf0, 0x40, 0x06, 0x01,
                        0x07, 0x42, 0x42,  0xff, 0xff, 0x01, 0x00, 0x00, 0xff, 0xff, 0xff,  0xff, 7,    0xae, 0xfe,
                        0x3f, 0x3f, 0xfe,  0x3f, 0x3f, 0x00, 17,   0xb2, 0x15, 0x19, 0x05,  0x23, 0x49, 0xaf, 0x03,
                        0x2e, 0x5c, 0xd2,  0xff, 0x10, 0x20, 0xfd, 0x20, 0xc0, 0x00, 14,    0xe8, 0x20, 0x6f, 0x04,
                        0x97, 0x97, 0x3e,  0x04, 0xdc, 0xdc, 0x3e, 0x06, 0xfa, 0x26,
                        0x3e, // the vendor says 15 bytes, lists 14
                        2,    0x75, 0x03,  0x04, 36,   0xe7, 0x3b, 0x00, 0x00, 0x7c, 0xa1,  0x8c, 0x20, 0x1a, 0xf0,
                        0xb1, 0x50, 0x00,  0x50, 0xb1, 0x50, 0xb1, 0x50, 0xd8, 0x00, 0x55,  0x00, 0xb1, 0x00, 0x45,
                        0xc9, 0x6a, 0xff,  0x5a, 0xd8, 0x18, 0x88, 0x15, 0xb1, 0x01, 0x01,  0x77, 8,    0xea, 0x13,
                        0x00, 0x04, 0x00,  0x00, 0x00, 0x00, 0x2c, 7,    0xb0, 0x22, 0x43,  0x11, 0x61, 0x25, 0x43,
                        0x43, 4,    0xb7,  0x00, 0x00, 0x73, 0x73, 2,    0xbf, 0xa6, 0xaa,  10,   0xa9, 0x00, 0x00,
                        0x73, 0xff, 0x00,  0x00, 0x03, 0x00, 0x00, 0x03, 37,   0xc8, 0x00,  0x00, 0x10, 0x1f, 0x36,
                        0x00, 0x5d, 0x04,  0x9d, 0x05, 0x10, 0xf2, 0x06, 0x60, 0x03, 0x11,  0xad, 0x00, 0xef, 0x01,
                        0x22, 0x2e, 0x0e,  0x74, 0x08, 0x32, 0xdc, 0x09, 0x33, 0x0f, 0xf3,  0x77, 0x0d, 0xb0, 0xdc,
                        0x03, 0xff, 37,    0xc9, 0x00, 0x00, 0x10, 0x1f, 0x36, 0x00, 0x5d,  0x04, 0x9d, 0x05, 0x10,
                        0xf2, 0x06, 0x60,  0x03, 0x11, 0xad, 0x00, 0xef, 0x01, 0x22, 0x2e,  0x0e, 0x74, 0x08, 0x32,
                        0xdc, 0x09, 0x33,  0x0f, 0xf3, 0x77, 0x0d, 0xb0, 0xdc, 0x03, 0xff,  1,    0x36, 0x00, 1,
                        0x11, 0x00, Pause, 10,   1,    0x29, 0x00, 1,    0x35, 0x00, Pause, 10,
        };

        // ST7121 (ours, 2026; M5Stack's esp_lcd_st7121.c): its vendor pages are opened first (60h
        // with keys), and no MADCTL or COLMOD before them, as the vendor warns: it takes the pixel
        // format from the video's packets. 5 ms between commands, as its driver.
        constexpr uint8_t St7121Init[] = {
                3,    0x60, 0x71, 0x21, 0xa2, 3,    0x60, 0x71, 0x21, 0xa3,  3,    0x60, 0x71, 0x21, 0xa4, 1,    0x78,
                0x21, 1,    0x79, 0xef, 1,    0xa4, 0x31, 6,    0xb7, 0x00,  0x00, 0x5f, 0x5f, 0x44, 0x1a, 7,    0xb0,
                0x22, 0x6b, 0x11, 0x89, 0x25, 0x43, 0x43, 2,    0xbf, 0xa7,  0xa7, 2,    0xa5, 0xf0, 0x03, 6,    0xd7,
                0x10, 0x2c, 0x14, 0x2a, 0x80, 0x80, 7,    0x90, 0x71, 0x23,  0x5a, 0x20, 0x24, 0x11, 0x21, 39,   0xa3,
                0x80, 0x01, 0x8c, 0xff, 0x45, 0x00, 0x00, 0x00, 0x00, 0x00,  0x46, 0x00, 0x00, 0x1e, 0x5c, 0x1e, 0x80,
                0x10, 0x00, 0x05, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46, 0x00,  0x00, 0x1e, 0x5c, 0x1e, 0x80, 0x10, 0xef,
                0x58, 0x00, 0x00, 0x00, 0xff, 55,   0xa6, 0x0a, 0x00, 0x24,  0x71, 0x36, 0x00, 0x00, 0x00, 0x68, 0x68,
                0x91, 0xff, 0x00, 0x24, 0x71, 0x37, 0x00, 0x00, 0x00, 0x68,  0x68, 0x91, 0xff, 0x00, 0x24, 0x71, 0x00,
                0x00, 0x00, 0x00, 0x68, 0x68, 0x91, 0xff, 0x00, 0x2c, 0x71,  0x00, 0x01, 0x00, 0x00, 0x68, 0x68, 0xff,
                0xff, 0x00, 0x08, 0x80, 0x08, 0x80, 0x06, 0x00, 0x00, 0x00,  0x00, 60,   0xa7, 0x1a, 0x1a, 0xc0, 0x64,
                0x40, 0x04, 0x15, 0x40, 0x00, 0x40, 0x00, 0x68, 0x68, 0x91,  0xff, 0x08, 0x80, 0x64, 0x40, 0x26, 0x37,
                0x40, 0x00, 0x00, 0x00, 0x68, 0x68, 0x91, 0xff, 0x08, 0x80,  0x64, 0x40, 0x8c, 0x9d, 0x40, 0x00, 0x00,
                0x00, 0x68, 0x68, 0x91, 0xff, 0x08, 0x80, 0x64, 0x40, 0xae,  0xbf, 0x00, 0x00, 0x20, 0x00, 0x68, 0x68,
                0x91, 0xff, 0x08, 0x80, 0x79, 44,   0xac, 0x1d, 0x18, 0x19,  0x1d, 0x18, 0x19, 0x04, 0x1c, 0x1d, 0x08,
                0x0a, 0x10, 0x12, 0x0c, 0x0e, 0x14, 0x16, 0x00, 0x1d, 0x1d,  0x1d, 0x1d, 0x1d, 0x18, 0x19, 0x1d, 0x18,
                0x19, 0x06, 0x1c, 0x1d, 0x09, 0x0b, 0x11, 0x13, 0x0d, 0x0f,  0x15, 0x17, 0x02, 0x1d, 0x1d, 0x1d, 0x1d,
                25,   0xad, 0x0c, 0x40, 0x46, 0x00, 0x07, 0x4b, 0x4b, 0xff,  0xff, 0xf0, 0x40, 0x0e, 0x01, 0x07, 0x42,
                0x42, 0xff, 0xff, 0x01, 0x00, 0x00, 0xff, 0xff, 0xff, 0xff,  7,    0xae, 0xf0, 0xff, 0x03, 0xf0, 0xff,
                0x03, 0x00, 17,   0xb2, 0x15, 0x19, 0x05, 0x23, 0x49, 0x2d,  0x03, 0x2e, 0x5c, 0xd2, 0xff, 0x10, 0x60,
                0xfd, 0x20, 0xc0, 0x00, 14,   0xe8, 0x20, 0x60, 0x04, 0x8e,  0x8e, 0x3e, 0x04, 0xdc, 0xdc, 0x3e, 0x06,
                0xfa, 0x26, 0x3e, 2,    0x75, 0x03, 0x04, 42,   0xe7, 0x4b,  0x00, 0x00, 0xbe, 0x4b, 0x8c, 0x20, 0x1a,
                0xf0, 0x7d, 0x14, 0x7d, 0x14, 0x7d, 0x14, 0x7d, 0x14, 0xff,  0x00, 0x32, 0x30, 0x73, 0x00, 0x00, 0xc8,
                0x6a, 0xff, 0x5a, 0x64, 0x38, 0x88, 0x15, 0xb1, 0x01, 0x01,  0x64, 0x01, 0x01, 0x7c, 0xff, 0x1a, 0x51,
                2,    0xe1, 0x0c, 0x0c, 3,    0xea, 0x15, 0x00, 0x01, 37,    0xc8, 0x00, 0x00, 0x04, 0x08, 0x10, 0x00,
                0x1f, 0x01, 0x39, 0x3e, 0x00, 0x78, 0x06, 0xe2, 0x02, 0x11,  0x33, 0x01, 0x7a, 0x0d, 0x21, 0xc4, 0x0b,
                0x19, 0x08, 0x32, 0xa0, 0x08, 0x1a, 0x0a, 0xf3, 0x7f, 0x0e,  0xc5, 0xe8, 0x03, 0xff, 37,   0xc9, 0x00,
                0x00, 0x04, 0x08, 0x10, 0x00, 0x1f, 0x01, 0x39, 0x3e, 0x00,  0x78, 0x06, 0xe2, 0x02, 0x11, 0x33, 0x01,
                0x7a, 0x0d, 0x21, 0xc4, 0x0b, 0x19, 0x08, 0x32, 0xa0, 0x08,  0x1a, 0x0a, 0xf3, 0x7f, 0x0e, 0xc5, 0xe8,
                0x03, 0xff, 3,    0x60, 0x71, 0x21, 0x00, 0,    0x11, Pause, 10,   0,    0x29, 1,    0x35, 0x00,
        };

        // The timings: 80 MHz from the 240 MHz PLL (M5Stack's: 70 for the ST712x in esp-bsp, 80 in
        // its later drivers and M5GFX), the porches the vendors'. Portrait, as the glass is.
        constexpr VideoTiming timing(uint16_t hSync, uint16_t hBack, uint16_t hFront, uint16_t vSync, uint16_t vBack,
                                     uint16_t vFront, uint32_t pixelKhz = 80'000) {
                VideoTiming t;
                t.pixelKhz = pixelKhz;
                t.hActive = 720;
                t.hSync = hSync;
                t.hBack = hBack;
                t.hFront = hFront;
                t.vActive = 1280;
                t.vSync = vSync;
                t.vBack = vBack;
                t.vFront = vFront;
                return t;
        }

        // The Raspberry Pi 7" glass as the bridge scans it: 800x480 at 20 MHz (the 240 MHz PLL over
        // 12; the Pi firmware's 25.98 MHz no integer divider of ours reaches). The porches are the
        // ESP32-P4 ones verified on the Waveshare kit (871x510 clocks, ~45 Hz): its maker warns
        // 46 back porch wants 23 front (Pi's 1 was not equivalent there). 154x86 mm active.
        constexpr VideoTiming Rpi7Timing {
                .pixelKhz = 20'000, .hActive = 800, .hFront = 23, .hSync = 2, .hBack = 46,
                .vActive = 480, .vFront = 7, .vSync = 2, .vBack = 21,
        };

        // TC358762 (the Raspberry Pi 7" display's bridge) — its registers as the legacy Linux panel
        // driver sets them (panel-raspberrypi-touchscreen.c, the sequence ESP32-P4 ports verified),
        // written over DSI generic long writes: two address bytes and four value bytes, little end
        // first (Linux's tc358762.c the same way). The two waits are the driver's (SYSCTRL, then
        // DSI_STARTDSI).
        constexpr uint8_t BridgeLaneOne = 0x3;      // DSI_LANEENABLE: the clock lane and lane 0
        inline constexpr BridgeReg BridgeInit[] = {
                {0x0210, BridgeLaneOne},                    // DSI_LANEENABLE
                {0x0164, 5},             {0x0168, 5},       // PPI_DxS_CLRSIPOCOUNT
                {0x0144, 0},             {0x0148, 0},       // PPI_DxS_ATMR
                {0x0114, 3},                               // PPI_LPTXTIMECNT
                {0x0450, 0},                               // SPICMR
                {0x0420, 0x00100150},                      // LCDCTRL: RGB888, its VTGEN
                {0x0464, 0x040f, 100},                     // SYSCTRL
                {0x0104, 1},                               // PPI_STARTPPI
                {0x0204, 1, 100},                          // DSI_STARTDSI
                {0x0480, 1},                               // GPIOC: PC0 an output...
                {0x0484, 1},                               // GPIOO: ... high: releases the bridge's and the LCD's resets
        };

        // Its power controller (an ATTINY on the display PCB, the Raspberry Pi's rpi_backlight and
        // panel drivers): I2C registers, read byte-wise. The ports are write-only; only REG_ID reads.
        constexpr uint8_t McuRegId = 0x80;      // its firmware's: 0xde revision 1, 0xc3 revision 2
        constexpr uint8_t McuRegPorta = 0x81;   // BIT(2): the panel's orientation, as the Linux driver leaves it
        constexpr uint8_t McuRegPortb = 0x82;   // read back: bit 0 low when powered
        constexpr uint8_t McuRegPowerOn = 0x85; // 1: power on (then wait on PORTB)
        constexpr uint8_t McuRegPwm = 0x86;     // the backlight's PWM byte

        constexpr unsigned int McuPowerWaitMs = 100; // for nPWRDWN to fall: the Linux driver's 100 tries

        // The Tab5's three are 5-inch 16:9 glass: ~62 × 111 mm active (from the diagonal; their data
        // sheets would say exactly), ~294 pixels an inch. Their tail is the bridge model's (a
        // PanelSequencer, the bridge's registers): empty — these take DCS `init` over the link.
        constexpr DsiPanelModel Models[] = {
                {"ILI9881C",
                 timing(40, 144, 40, 4, 20, 108),
                 Ili9881cInit,
                 sizeof(Ili9881cInit),
                 0,
                 false,
                 62,
                 111,
                 {},
                 nullptr,
                 0},
                {"ST7123",
                 timing(2, 40, 40, 2, 8, 220),
                 St7123Init,
                 sizeof(St7123Init),
                 0,
                 false,
                 62,
                 111,
                 {},
                 nullptr,
                 0},
                // ST7121 at 80 MHz, 64.6 Hz. Tried 60 MHz (48.5 Hz, a quarter less PSRAM for the scan,
                // against tab5.md step 18's underruns): the panel flickered (2026-11-24).
                {"ST7121",
                 timing(2, 40, 40, 20, 24, 220),
                 St7121Init,
                 sizeof(St7121Init),
                 5,
                 true,
                 62,
                 111,
                 {},
                 nullptr,
                 0},
                // The Raspberry Pi 7": its own bridge sequence above, not DCS, and its power
                // controller probed at 0x45: the rails and resets come up through it, the bridge's
                // registers go over the link, the backlight is its PWM byte. 800x480 landscape as
                // the glass is, on one DSI lane.
                DsiPanelModel{
                        .name = "TC358762",
                        .timing = Rpi7Timing,
                        .tested = false,
                        .widthMm = 154,
                        .heightMm = 86,
                        .sequencer =
                                PanelSequencer{
                                        .address = 0x45,
                                        .powerReg = McuRegPowerOn,
                                        .readyReg = McuRegPortb,
                                        .readyMask = 1, // nPWRDWN: low once the rails are up
                                        .powerWaitMs = McuPowerWaitMs,
                                        .pwmReg = McuRegPwm,
                                        .turnReg = McuRegPorta,
                                        .turnValue = 0x04, // the panel's orientation, as the Linux driver leaves it
                                },
                        .bridgeInit = BridgeInit,
                        .bridgeRegs = sizeof(BridgeInit) / sizeof(BridgeInit[0]),
                },
        };
        static_assert(sizeof(Models) / sizeof(Models[0]) == size_t(BoardPanel::Tc358762) + 1, "a model a panel");

        constexpr unsigned int ProbeTimeoutMs = 50;
        constexpr unsigned int ProbeRounds = 10;  // tried this many times, ProbeRetryMs apart:
        constexpr unsigned int ProbeRetryMs = 50; // half a second for the chips to come up
        constexpr uint32_t     ProbeHz = 400'000;
        constexpr unsigned int LineTimeoutMs = 100; // the backlight's line (an expander's, on some board)

        BMDS_SYSCONF(displayBrightness, "display/brightness", Config::Type::Int, "80",
                     "A panel's backlight in percent (1 the dimmest, 100 the brightest); no effect on HDMI", 1, 100,
                     nullptr, nullptr)

        constinit StaticObject<SysConf::Watcher> brightnessWatcher;

        void brightnessChanged(void *arg) {
                static_cast<DsiPanel *>(arg)->applyBrightness();
                return;
        }

        // Percent to the PWM's share: squared, as the eye sees light, over the range the backlight
        // dims in (BoardDisplay::backlightMin up to all): 1 % its dimmest, 100 % full.
        uint16_t permille(uint8_t percent) {
                const uint32_t min = board().display.backlightMin;
                const uint32_t low = min < 1 ? 1 : (min > 1000 ? 1000 : min);
                return uint16_t(low + (1000 - low) * (uint32_t(percent) * percent) / 10000);
        }

        // Sends a model's command stream: `count, command, parameters`, or `Pause, tens of ms`.
        Error send(Scanout &scanout, const uint8_t *stream, size_t bytes, uint8_t gapMs) {
                size_t at = 0;
                while (at + 1 < bytes) {
                        const uint8_t count = stream[at];
                        if (count == Pause) {
                                Task::sleep(unsigned(stream[at + 1]) * 10);
                                at += 2;
                                continue;
                        }
                        if (at + 2 + count > bytes) return Error::Invalid;
                        const Error err = scanout.dcsWrite(stream[at + 1], ByteSpan(stream + at + 2, count));
                        if (err.isError()) return err;
                        if (gapMs != 0) Task::sleep(gapMs);
                        at += 2 + count;
                }
                return at == bytes ? Error::Ok : Error::Invalid;
        }

} // namespace

const DsiPanelModel &DsiPanelModel::of(BoardPanel panel) {
        return Models[size_t(panel)];
}

uint8_t DsiPanel::brightness() {
        const Result<int32_t> v = SysConf::getInt(StringView(bmdsConf_displayBrightness.key));
        if (v.isError()) return 80;
        return uint8_t(v.value() < 1 ? 1 : (v.value() > 100 ? 100 : v.value()));
}

Error DsiPanel::probe(const BoardPanelProbe &probe, bool &matched) {
        matched = false;
        switch (probe.kind) {
                case BoardPanelProbe::Kind::Always: matched = true; return Error::Ok;
                case BoardPanelProbe::Kind::I2cAnswers: {
                        const Error err = _bus.probe(probe.address, ProbeTimeoutMs);
                        matched = err.isOk();
                        return err == Error::NotFound ? Error::Ok : err;
                }
                case BoardPanelProbe::Kind::I2cReg16: {
                        if (_bus.probe(probe.address, ProbeTimeoutMs).isError()) return Error::Ok; // not this one
                        auto [device, derr] = _bus.device(probe.address, ProbeHz, ProbeTimeoutMs);
                        if (derr.isError()) return derr;
                        const uint8_t reg[] = {uint8_t(probe.reg >> 8), uint8_t(probe.reg & 0xff)};
                        uint8_t       value = 0;
                        const Error   err = device->writeRead(ByteSpan(reg, sizeof(reg)), WritableByteSpan(&value, 1),
                                                              ProbeTimeoutMs);
                        if (err.isError()) return err;
                        matched = value == probe.value;
                        return Error::Ok;
                }
        }
        return Error::Ok;
}

Error DsiPanel::attach() {
        if (_model != nullptr) return Error::Ok;
        // The probes' chips (touch controllers) answer some time after their reset is let go at
        // the power-on steps: recovery asked ~150 ms after the start and found none (step 8).
        const BoardPanelChoice *found = nullptr;
        for (unsigned int round = 0; found == nullptr && round < ProbeRounds; ++round) {
                if (round != 0) Task::sleep(ProbeRetryMs);
                for (const BoardPanelChoice &choice : board().display.panels) {
                        bool        matched = false;
                        const Error err = probe(choice.probe, matched);
                        if (err.isError() && err != Error::IoError && err != Error::Timeout) return err;
                        if (matched) {
                                found = &choice;
                                break;
                        }
                }
        }
        if (found != nullptr) {
                _model = &DsiPanelModel::of(found->panel);
                _choice = found;
                bmdsInfo("Display: %s panel, %ux%u%s", _model->name, unsigned(_model->timing.hActive),
                         unsigned(_model->timing.vActive), _model->tested ? "" : " (untested: its vendor's setup)");
                if (_model->sequencer.address != 0) {
                        auto [device, derr] = _bus.device(_model->sequencer.address, ProbeHz, ProbeTimeoutMs);
                        if (derr.isError()) return derr;
                        _bridge = device;
                }
                if (!brightnessWatcher.isCreated()) {
                        brightnessWatcher.create();
                        const Error werr = brightnessWatcher->start(StringView(bmdsConf_displayBrightness.key),
                                                                    brightnessChanged, this);
                        if (werr.isError()) bmdsWarn("display/brightness isn't followed: %s", werr.desc());
                }
                return Error::Ok;
        }
        bmdsWarn("Display: none of the board's panels answered its probe");
        return Error::NotFound;
}

Error DsiPanel::prepare(const VideoTiming &timing, uint8_t lanes) {
        (void)lanes;
        if (_model == nullptr) return Error::InvalidState;
        // The panel takes its own timing only (Display::start() asks it).
        return timing.hActive == _model->timing.hActive && timing.vActive == _model->timing.vActive
                       ? Error::Ok
                       : Error::NotSupported;
}

Error DsiPanel::linkUp(Scanout &scanout, bool rebuilt) {
        if (_model == nullptr) return Error::InvalidState;
        if (rebuilt && _set) return Error::Ok; // the panel kept its setup through the link's rebuild
        if (_model->sequencer.address != 0) {
                // A bridge model's: the display's own setup, as its entry says (sequencerUp()).
                const Error err = sequencerUp(scanout);
                _set = err.isOk();
                if (err.isError()) bmdsWarn("Display: the bridge setup: %s", err.desc());
                return err;
        }
        Error err = send(scanout, SoftReset, sizeof(SoftReset), 0);
        if (err.isOk()) err = send(scanout, _model->init, _model->initBytes, _model->gapMs);
        _set = err.isOk();
        return err;
}

// A bridge model's way up: the display's power controller brings the rails and resets, the bridge's
// registers go over the link's low-power writes, then the controller takes the panel's turn. All of
// it its model entry's (PanelSequencer, bridgeInit): a new bridge screen defines itself there.
Error DsiPanel::sequencerUp(Scanout &scanout) {
        if (_bridge == nullptr) return Error::InvalidState;
        const PanelSequencer &sq = _model->sequencer;
        Error                 err = _bridge->writeRegister(sq.powerReg, 1, ProbeTimeoutMs);
        if (err.isOk() && sq.powerWaitMs != 0) { // its nPWRDWN: the panel's rails up
                bool powered = false;
                for (unsigned int try1 = 0; try1 < sq.powerWaitMs && !powered; ++try1) {
                        Task::sleep(1);
                        auto [ready, rerr] = _bridge->readRegister(sq.readyReg, ProbeTimeoutMs);
                        if (rerr.isOk()) powered = (ready & sq.readyMask) == 0;
                }
                if (!powered) err = Error::Timeout;
        }
        for (size_t at = 0; err.isOk() && at < _model->bridgeRegs; ++at) {
                const BridgeReg &wr = _model->bridgeInit[at];
                const uint8_t    msg[] = {uint8_t(wr.reg),        uint8_t(wr.reg >> 8),    uint8_t(wr.value),
                                          uint8_t(wr.value >> 8), uint8_t(wr.value >> 16), uint8_t(wr.value >> 24)};
                err = scanout.genericWriteLong(ByteSpan(msg));
                if (err.isOk() && wr.pauseMs != 0) Task::sleep(wr.pauseMs); // the entry's waits
        }
        if (err.isOk() && sq.turnReg != 0) err = _bridge->writeRegister(sq.turnReg, sq.turnValue, ProbeTimeoutMs);
        return err;
}

Error DsiPanel::started() {
        return light(_wantOn);
}

Error DsiPanel::setOutput(bool on) {
        _wantOn = on;
        return light(on);
}

void DsiPanel::stopped() {
        (void)light(false);
        if (_bridge != nullptr) // the display back down
                (void)_bridge->writeRegister(_model->sequencer.powerReg, 0, ProbeTimeoutMs);
        if (_pwm) SystemPwm::stop(board().display.backlightPwm);
        _pwm = false;
        _set = false;
        return;
}

// The backlight: the bridge model's power controller's PWM byte; else PWM at display/brightness on
// the board's channel, or the line alone (no PWM on this board, or the channel not to be had: full
// on).
Error DsiPanel::light(bool on) {
        if (_model != nullptr && _model->sequencer.pwmReg != 0) {
                _lit = on;
                if (_bridge == nullptr) return Error::InvalidState;
                const uint16_t share = on ? backlightPermille() : 0;
                return _bridge->writeRegister(_model->sequencer.pwmReg, uint8_t(share * 255u / 1000u), ProbeTimeoutMs);
        }
        const BoardDisplay &d = board().display;
        if (!d.backlight.isValid()) return Error::Ok;
        _lit = on;
        if (backlightHz() != 0) {
                const uint16_t duty = on ? backlightPermille() : 0;
                if (_pwm) return SystemPwm::setDuty(d.backlightPwm, duty);
                if (!on) return BoardLines::set(d.backlight, false, LineTimeoutMs);
                const Error err = SystemPwm::start(d.backlightPwm, d.backlight.gpio, backlightHz(), duty, "backlight");
                if (err.isOk()) {
                        _pwm = true;
                        return Error::Ok;
                }
                bmdsWarn("Display: the backlight's PWM: %s: full on", err.desc());
        }
        return BoardLines::set(d.backlight, on, LineTimeoutMs);
}

void DsiPanel::applyBrightness() {
        if (_lit && _model != nullptr && _model->sequencer.pwmReg != 0) {
                (void)light(true);
                return;
        } // its PWM byte
        if (_lit && _pwm) (void)SystemPwm::setDuty(board().display.backlightPwm, backlightPermille());
        return;
}

uint32_t DsiPanel::backlightHz() const {
        const BoardDisplay &d = board().display;
        if (d.backlightHz == 0 || !d.backlight.isGpio() || d.backlight.activeLow) return 0;
        return _hz != 0 ? _hz : d.backlightHz;
}

uint16_t DsiPanel::backlightPermille() const {
        const uint16_t share = _testPermille != 0 ? _testPermille : permille(brightness());
        if (!_dimmed) return share;
        // Dimmed: a fifth, but not under the board's dimmest (where it would go dark).
        const uint16_t least = board().display.backlightMin;
        return share / 5 > least ? uint16_t(share / 5) : share < least ? share : least;
}

Error DsiPanel::setDimmed(bool dimmed) {
        if (_dimmed == dimmed) return Error::Ok;
        _dimmed = dimmed;
        if (_model != nullptr && _model->sequencer.pwmReg != 0) return _lit ? light(true) : Error::Ok; // its PWM byte
        if (_lit && _pwm) return SystemPwm::setDuty(board().display.backlightPwm, backlightPermille());
        return backlightHz() != 0 ? Error::Ok : Error::NotSupported; // on or off only: nothing to dim
}

Error DsiPanel::testBacklight(uint32_t hz, uint16_t permille) {
        if (permille > 1000) return Error::Invalid;
        _hz = hz;
        _testPermille = permille;
        if (_pwm) SystemPwm::stop(board().display.backlightPwm); // started again at the new frequency
        _pwm = false;
        return _lit ? light(true) : Error::Ok;
}

BMDS_NAMESPACE_END
