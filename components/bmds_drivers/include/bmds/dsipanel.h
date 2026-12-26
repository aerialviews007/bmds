/**
 * @file      dsipanel.h
 * @copyright Jason Howard. All rights reserved.
 *
 * SPDX-License-Identifier: MIT
 * See LICENSE file in the project root folder for license information.
 */

#pragma once

#include <cstddef>
#include <cstdint>
#include <bmds/board.h>
#include <bmds/config.h>
#include <bmds/displaylink.h>
#include <bmds/edid.h>
#include <bmds/error.h>

BMDS_NAMESPACE_BEGIN

class I2cBus;
class I2cDevice;

/**
 * @brief One register of a DSI-to-DPI bridge's setup (`bridgeInit`): sent as a
 *        DSI generic long write — two address bytes and four value bytes,
 *        little end first (the Linux bridge drivers' way).
 */
struct BridgeReg {
                uint16_t reg;         ///< The bridge's register.
                uint32_t value;       ///< What to write there.
                uint16_t pauseMs = 0; ///< Waited after this write (0: nothing).
};

/**
 * @brief The power controller behind a DSI-to-DPI bridge: a small MCU on the
 *        display PCB (the Raspberry Pi 7" touchscreen's ATTINY-compatible one)
 *        that holds the panel's rails and resets and drives its backlight.
 *
 * @p powerReg takes 1 to bring the rails up; @p readyReg is then read, 1 ms a
 * try for @p powerWaitMs tries, until @p readyMask's bit falls (the
 * controller's nPWRDWN). The backlight's per-mille share becomes a byte at
 * @p pwmReg (0: on or off only, the board's line). @p turnReg, when set,
 * takes @p turnValue after the bridge's registers (the panel's orientation).
 */
struct PanelSequencer {
                uint8_t  address = 0;     ///< Its 7-bit I2C address (0: no bridge: the panel's own `init` is DCS).
                uint8_t  powerReg = 0;    ///< 1 here: the display's rails and resets come up.
                uint8_t  readyReg = 0;    ///< Read back while they come up...
                uint8_t  readyMask = 0;   ///< ...until this bit is low.
                uint16_t powerWaitMs = 0; ///< Tries, 1 ms each (0: no wait).
                uint8_t  pwmReg = 0;      ///< The backlight's PWM byte (0: on or off only).
                uint8_t  turnReg = 0;     ///< The orientation register (0: written nothing).
                uint8_t  turnValue = 0;   ///< What it takes.
};

/**
 * @brief A MIPI-DSI screen model: its timing and the commands that set it up
 *        (the vendors' sequences, devplan/tab5.md §3.4). One entry per
 *        `BoardPanel`, found by `of()`: what a board offers is its
 *        `BoardDisplay::panels` choices, probed in order at `attach()`.
 *
 * A glass with its controller on the link (`ILI9881C`, `ST712x`): `init` is a
 * byte stream of commands, each `count, command, count parameters`, sent as
 * DCS writes in low power before the video starts; `count` = `Pause` is
 * instead a pause of the next byte × 10 ms.
 *
 * A screen behind a DSI-to-DPI bridge (the Raspberry Pi 7" touchscreen: the
 * TC358762 bridge, its power controller on I2C): `sequencer` and
 * `bridgeInit` say so — the rails up through the controller, the bridge's
 * registers over the link, no DCS. A new screen option: an entry here, a
 * `BoardPanel` value, and a board choice with its probe (and its own `lanes`
 * when the link differs).
 */
struct DsiPanelModel {
                /** @brief `count` meaning a pause (no command has 255 parameters). */
                static constexpr uint8_t Pause = 0xff;

                const char      *name = "";      ///< The controller's name, `"ST7121"`.
                VideoTiming      timing;         ///< Its only timing (portrait as the glass is).
                const uint8_t   *init = nullptr; ///< The DCS command stream (a bridge model: none).
                size_t           initBytes = 0;  ///< Its length.
                uint8_t          gapMs = 0;      ///< A pause after every command (the vendor's).
                bool             tested = false; ///< Seen working on a board.
                uint16_t         widthMm = 0;    ///< Its active area's width, as `timing` stands (0: unknown).
                uint16_t         heightMm = 0;   ///< And height: with the pixels, the density (`devplan/uiscale.md`).
                PanelSequencer   sequencer;      ///< The display's power controller behind a bridge (address 0: none).
                const BridgeReg *bridgeInit = nullptr; ///< The bridge's registers, generic long writes (0: none).
                size_t           bridgeRegs = 0;       ///< How many.

                /** @brief Returns the model of @p panel. */
                static const DsiPanelModel &of(BoardPanel panel);
};

/**
 * @brief The board's DSI panel as a `DisplayLink` (`BoardDisplayLink::Panel`):
 *        which of the board's panels is fitted (`BoardDisplay::panels`, probed
 *        on its bus at `attach()`), its commands with the link up, and its
 *        backlight: PWM on the board's channel (`display/brightness`), or on
 *        and off.
 *
 * Its commands go once a start (the panel's software reset first, so a
 * restart finds it as at power-on); a rebuilt link finds the panel as it
 * was. The backlight lights when the video runs and the output is on.
 *
 * @par Thread Safety
 * Not thread-safe; owned by its `Display`, which serializes calls. The
 * brightness setting's watcher only changes the PWM's duty.
 */
class DsiPanel final : public DisplayLink {
        public:
                /** @brief A panel whose probes run on @p bus. */
                explicit DsiPanel(I2cBus &bus) : _bus(bus) {}

                const char *name() const override { return _model != nullptr ? _model->name : "DSI panel"; }
                Kind        kind() const override { return Kind::Panel; }

                /**
                 * @brief Tells which of the board's panels is fitted (the first whose probe matches).
                 * @return `Ok`, `NotFound` (none matched), or the bus's error.
                 * @blocking
                 */
                Error attach() override;

                /** @brief Nothing to do before the link: the panel is set up with it (`linkUp()`). */
                Error prepare(const VideoTiming &timing, uint8_t lanes) override;

                /** @brief Sends the panel's commands, unless @p rebuilt. @blocking */
                Error linkUp(Scanout &scanout, bool rebuilt) override;

                /** @brief The backlight lit (if the output is on). @blocking */
                Error started() override;

                /** @brief The backlight on (at `display/brightness`) or off. @blocking */
                Error setOutput(bool on) override;

                /** @brief The backlight off; the next start sets the panel up again. */
                void stopped() override;

                /** @brief The panel's timing (after `attach()`). */
                const VideoTiming *fixedTiming() const override {
                        return _model != nullptr ? &_model->timing : nullptr;
                }

                /** @brief Returns the panel's model, or null before `attach()` found it. */
                const DsiPanelModel *model() const { return _model; }

                /** @brief Returns the board choice `attach()` matched (its own `lanes`, its probe),
                 *         or null before the match: what `Display::start()` sizes the link with. */
                const BoardPanelChoice *choice() const { return _choice; }

                /** @brief Returns the backlight's brightness in percent (`display/brightness`). */
                static uint8_t brightness();

                /** @brief Applies `display/brightness` (its watcher's). */
                void applyBrightness();

                /** @brief The backlight at a fifth of its brightness (never under the board's least), or back. */
                Error setDimmed(bool dimmed) override;

                /**
                 * @brief Runs the backlight's PWM at @p hz (0: the board's) and, if @p permille
                 *        isn't 0, that share of each period instead of `display/brightness`'s
                 *        (a test aid: `display backlight`). Kept until the next call.
                 * @blocking
                 */
                Error testBacklight(uint32_t hz, uint16_t permille);

                /** @brief Returns the backlight's PWM frequency (0: none, on or off only). */
                uint32_t backlightHz() const;

                /** @brief Returns the backlight's share of each period now, in per mille. */
                uint16_t backlightPermille() const;

        private:
                Error probe(const BoardPanelProbe &probe, bool &matched);
                Error light(bool on);
                Error sequencerUp(Scanout &scanout); // a bridge model's: the display's rails, the bridge's registers
                bool  bridgeBacklight() const {      // the model's backlight is its controller's PWM byte
                        return _model != nullptr && _model->sequencer.pwmReg != 0;
                }

                I2cBus                 &_bus;
                const DsiPanelModel    *_model = nullptr;
                const BoardPanelChoice *_choice = nullptr; // the board's choice that matched (`attach()`)
                I2cDevice              *_bridge = nullptr; // a bridge model's power controller (`sequencer`)
                bool                    _set = false;      // its commands sent since the scan started
                bool                    _lit = false;      // the backlight on
                bool                    _pwm = false;      // the backlight's PWM channel held
                uint32_t                _hz = 0;           // testBacklight()'s frequency (0: the board's)
                uint16_t                _testPermille = 0; // and its share (0: display/brightness's)
                bool                    _wantOn = true;    // the output on (setOutput())
                bool                    _dimmed = false;   // setDimmed()
};

BMDS_NAMESPACE_END
