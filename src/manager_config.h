/**
 * @file manager_config.h
 * @brief Configuration types shared by the state managers: MIDI map, LED pattern map,
 *        value parameters and configuration error codes.
 *
 * Heap-free. All types are plain data and are validated explicitly. MidiMap and PatternMap
 * are literal types and can be defined and validated at compile time.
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
    InvalidMessage = 9, ///< A MIDI message in the map is invalid.
    InvalidPattern = 10 ///< A pattern in the pattern map is invalid.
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
 * Every entry is required. Call validate() once at start-up, or in a static_assert when the
 * map is a constexpr constant.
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

    /**
     * @brief Check the map. Usable in constant expressions.
     * @return None, ValueRange (bad channel) or InvalidMessage (any message invalid or unset).
     */
    constexpr ConfigError validate() const
    {
        if (channel > midi_limits::kMaximumChannel)
        {
            return ConfigError::ValueRange;
        }

        bool valid = snapMode.isValid() && presetUp.isValid() && presetDown.isValid() &&
                     presetMode.isValid() && looperRecordOverdub.isValid() &&
                     looperStopPlay.isValid() && looperUndo.isValid() && looperClear.isValid();
        for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
        {
            valid = valid && snap[index].isValid();
        }
        for (size_t index = 0; index < manager_limits::kStompCount; ++index)
        {
            valid = valid && stompOn[index].isValid() && stompOff[index].isValid();
        }
        return valid ? ConfigError::None : ConfigError::InvalidMessage;
    }
};

/**
 * @brief NeoPixel patterns for each LED state. Every pattern defaults to off.
 *
 * Literal type. Call validate() once at start-up, or in a static_assert when the map is a
 * constexpr constant.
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

    /**
     * @brief Check the map. Usable in constant expressions.
     * @return None, or InvalidPattern if any pattern is invalid.
     */
    constexpr ConfigError validate() const
    {
        bool valid = snapPassive.isValid() && looperEmpty.isValid() && looperRecording.isValid() &&
                     looperPlaying.isValid() && looperOverdubbing.isValid() &&
                     looperStopped.isValid();
        for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
        {
            valid = valid && snapActive[index].isValid();
        }
        for (size_t index = 0; index < manager_limits::kStompCount; ++index)
        {
            valid = valid && stompOn[index].isValid();
        }
        return valid ? ConfigError::None : ConfigError::InvalidPattern;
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
