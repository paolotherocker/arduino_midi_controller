/**
 * @file manager_config.h
 * @brief Configuration types shared by the state managers: MIDI map, LED pattern map,
 *        value parameters and configuration error codes.
 *
 * Heap-free. All types are plain data. MidiMap and PatternMap are literal types and can be
 * defined at compile time. They are not validated: every entry must be set to a valid value.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "midi.h"
#include "neopixel_manager.h"

/**
 * @brief Error codes returned by the managers and shown on the display. None means success.
 * @note Numeric values are the codes shown on the display and are stable.
 */
enum class ConfigError : uint8_t
{
    None = 0,
    LedMapSize = 1,
    ValueRange = 2,
    ValueUnconfigured = 3,
    QueueOverflow = 4,
    SnapDefault = 6,
    InvalidAction = 8,  ///< The action does not belong to the manager.
    InvalidMessage = 9, ///< Reserved. Not returned by the library.
    InvalidPattern = 10 ///< Reserved. Not returned by the library.
};

/** @brief Fixed counts for the controller layout. */
namespace manager_limits
{
    constexpr size_t kSnapCount = 8;
    constexpr size_t kSnapGroupCount = 4;
    constexpr size_t kStompCount = 4;
} // namespace manager_limits

/**
 * @brief The MidiMessage sent for each controller event.
 *
 * Every entry is required and must be a valid message. The map is not checked.
 */
struct MidiMap
{
    uint8_t channel = 0; ///< Default channel for value parameters, 0 to 15.
    MidiMessage snap[manager_limits::kSnapCount];
    MidiMessage snapMode;
    MidiMessage presetUp;
    MidiMessage presetDown;
    MidiMessage presetMode;
    MidiMessage looperRecordOverdub;
    MidiMessage looperStopPlay;
    MidiMessage looperUndo;
    MidiMessage looperClear;
    MidiMessage stompOn[manager_limits::kStompCount];
    MidiMessage stompOff[manager_limits::kStompCount];
};

/**
 * @brief NeoPixel patterns for each LED state. Every pattern defaults to off.
 *
 * Literal type. Patterns set by the user must be valid. The map is not checked.
 */
struct PatternMap
{
    NeoPixelPattern snapActive[manager_limits::kSnapCount]; ///< One per snap.
    NeoPixelPattern snapPassive;                            ///< Shared by inactive groups.
    NeoPixelPattern looperEmpty;
    NeoPixelPattern looperRecording;
    NeoPixelPattern looperPlaying;
    NeoPixelPattern looperOverdubbing;
    NeoPixelPattern looperStopped;
    NeoPixelPattern stompOn[manager_limits::kStompCount]; ///< Shown while the stomp is on.

    /** @brief Set every pattern to off. */
    constexpr PatternMap()
        : snapActive{},
          snapPassive(NeoPixelPattern::off()),
          looperEmpty(NeoPixelPattern::off()),
          looperRecording(NeoPixelPattern::off()),
          looperPlaying(NeoPixelPattern::off()),
          looperOverdubbing(NeoPixelPattern::off()),
          looperStopped(NeoPixelPattern::off()),
          stompOn{}
    {
        for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
        {
            snapActive[index] = NeoPixelPattern::off();
        }
        for (size_t index = 0; index < manager_limits::kStompCount; ++index)
        {
            stompOn[index] = NeoPixelPattern::off();
        }
    }
};

/** @brief A value target: one MIDI control change with a range. */
struct ValueParameter
{
    static constexpr uint8_t kDefaultChannel = UINT8_MAX; ///< Use MidiMap::channel.

    char label = '?';                  ///< Single display character.
    uint8_t controller = 0;            ///< CC number, 0 to 127.
    uint8_t minimumValue = 0;          ///< 0 to 127.
    uint8_t maximumValue = 100;        ///< minimumValue to 127.
    uint8_t step = 1;                  ///< Change per encoder step, at least 1.
    uint8_t value = 0;                 ///< Current value, within the range. Updated by ValueManager.
    uint8_t channel = kDefaultChannel; ///< 0 to 15, or kDefaultChannel.
};
