/**
 * @file config.h
 * @brief Selects the board and validates its settings at compile time.
 *
 * Include exactly one board header below. Every board header defines the same names in
 * namespace config (see config_pico.h for the full list). Optional hardware is switched off
 * with kHasDisplay and kHasEncoder.
 */
#pragma once

#include "config_common.h"

// Select the board by changing this include.
#include "config_pico.h"

static_assert(config::kControlButtonCount > 0, "At least one control button is required");
static_assert(config::kStripCount > 0, "At least one strip is required");
static_assert(config::kStripCount <= NeoPixelManager::kMaximumSubsets,
              "More strips than NeoPixelManager subsets");
static_assert(config::kUpdateIntervalMilliseconds > 0, "Update interval must be positive");
static_assert(!config::kHasDisplay ||
                  (config::kDisplayClockPin != config::kNoPin &&
                   config::kDisplayDataPin != config::kNoPin &&
                   config::kDisplayClockPin != config::kDisplayDataPin),
              "A fitted display needs two distinct pins");
static_assert(!config::kHasEncoder ||
                  (config::kEncoderClockPin != config::kNoPin &&
                   config::kEncoderDataPin != config::kNoPin &&
                   config::kEncoderSwitchPin != config::kNoPin &&
                   config::kEncoderClockPin != config::kEncoderDataPin),
              "A fitted encoder needs clock, data and switch pins");
static_assert(!config::kHasEncoder || config::kValueParameterCount > 0,
              "A fitted encoder needs at least one value parameter");

namespace config
{
    namespace map_check
    {
        /** @brief True if every element of the array reports isValid(). */
        template <typename Element, size_t Count>
        constexpr bool allValid(const Element (&elements)[Count])
        {
            for (size_t index = 0; index < Count; ++index)
            {
                if (!elements[index].isValid())
                {
                    return false;
                }
            }
            return true;
        }
    } // namespace map_check
} // namespace config

static_assert(config::kMidiMap.channel <= midi_limits::kMaximumChannel,
              "MIDI map default channel must be 0 to 15");
static_assert(config::map_check::allValid(config::kMidiMap.snap),
              "MIDI map: invalid snap message");
static_assert(config::kMidiMap.snapMode.isValid(), "MIDI map: invalid snapMode message");
static_assert(config::kMidiMap.presetUp.isValid(), "MIDI map: invalid presetUp message");
static_assert(config::kMidiMap.presetDown.isValid(), "MIDI map: invalid presetDown message");
static_assert(config::kMidiMap.presetMode.isValid(), "MIDI map: invalid presetMode message");
static_assert(config::kMidiMap.looperRecordOverdub.isValid(),
              "MIDI map: invalid looperRecordOverdub message");
static_assert(config::kMidiMap.looperStopPlay.isValid(),
              "MIDI map: invalid looperStopPlay message");
static_assert(config::kMidiMap.looperUndo.isValid(), "MIDI map: invalid looperUndo message");
static_assert(config::kMidiMap.looperClear.isValid(), "MIDI map: invalid looperClear message");
static_assert(config::map_check::allValid(config::kMidiMap.stompOn),
              "MIDI map: invalid stompOn message");
static_assert(config::map_check::allValid(config::kMidiMap.stompOff),
              "MIDI map: invalid stompOff message");

static_assert(config::map_check::allValid(config::kPatternMap.snapActive),
              "Pattern map: invalid snapActive pattern");
static_assert(config::kPatternMap.snapPassive.isValid(),
              "Pattern map: invalid snapPassive pattern");
static_assert(config::kPatternMap.looperEmpty.isValid(),
              "Pattern map: invalid looperEmpty pattern");
static_assert(config::kPatternMap.looperRecording.isValid(),
              "Pattern map: invalid looperRecording pattern");
static_assert(config::kPatternMap.looperPlaying.isValid(),
              "Pattern map: invalid looperPlaying pattern");
static_assert(config::kPatternMap.looperOverdubbing.isValid(),
              "Pattern map: invalid looperOverdubbing pattern");
static_assert(config::kPatternMap.looperStopped.isValid(),
              "Pattern map: invalid looperStopped pattern");
static_assert(config::map_check::allValid(config::kPatternMap.stompOn),
              "Pattern map: invalid stompOn pattern");
