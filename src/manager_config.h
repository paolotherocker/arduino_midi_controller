/**
 * @file manager_config.h
 * @brief Configuration types shared by the state managers: MIDI map, LED pattern map,
 *        value parameters and configuration error codes.
 *
 * Heap-free. All types are plain data and are validated explicitly. MidiMap is a literal
 * type and can be defined and validated at compile time.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "midi.h"
#include "neopixel_manager.h"

/** @brief Error codes returned by the managers and shown on the display. None means success. */
enum class ConfigError : uint8_t
{
    None = 0,
    LedMapSize = 1,
    ValueRange = 2,
    ValueUnconfigured = 3,
    QueueOverflow = 4,
    StompUnconfigured = 5,
    SnapDefault = 6,
    LooperUnconfigured = 7,
    InvalidAction = 8,  ///< The action does not belong to the manager.
    InvalidMessage = 9  ///< A required MIDI message is invalid.
};

/** @brief Fixed counts for the controller layout. */
namespace manager_limits
{
constexpr size_t kSnapCount = 8;
constexpr size_t kSnapGroupCount = 4;
constexpr size_t kStompCount = 4;
}  // namespace manager_limits

/** @brief True if the message is usable. An unassigned optional message is a default MidiMessage. */
constexpr bool isMessageAssigned(const MidiMessage& message)
{
    return message.isValid();
}

/** @brief Helpers for MidiMap validation. */
namespace manager_detail
{
constexpr bool isUnassigned(const MidiMessage& message)
{
    return message.status() == MidiResult::InvalidMessage;
}

constexpr bool isValidOptional(const MidiMessage& message)
{
    return message.isValid() || isUnassigned(message);
}
}  // namespace manager_detail

/**
 * @brief The MidiMessage sent for each controller event.
 *
 * Optional entries (looper, stomps) left default-constructed are unassigned.
 * A stomp needs both its on and off message, or neither. Call validate() once at start-up,
 * or in a static_assert when the map is a constexpr constant.
 */
struct MidiMap
{
    uint8_t channel = 0;  ///< Default channel for value parameters, 0 to 15.
    MidiMessage snap[manager_limits::kSnapCount];
    MidiMessage snapMode;
    MidiMessage presetUp;
    MidiMessage presetDown;
    MidiMessage presetMode;
    MidiMessage looperRecordOverdub;  ///< Optional.
    MidiMessage looperStopPlay;       ///< Optional.
    MidiMessage looperUndo;           ///< Optional.
    MidiMessage looperClear;          ///< Optional.
    MidiMessage stompOn[manager_limits::kStompCount];   ///< Optional, paired with stompOff.
    MidiMessage stompOff[manager_limits::kStompCount];  ///< Optional, paired with stompOn.

    /**
     * @brief Check the map. Usable in constant expressions.
     * @return None, ValueRange (bad channel), InvalidMessage (required message invalid, or an
     *         optional message built from bad arguments) or StompUnconfigured (unpaired stomp).
     */
    constexpr ConfigError validate() const
    {
        using manager_detail::isValidOptional;
        if (channel > midi_limits::kMaximumChannel)
        {
            return ConfigError::ValueRange;
        }

        bool requiredValid = snapMode.isValid() && presetUp.isValid() && presetDown.isValid() &&
                             presetMode.isValid();
        for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
        {
            requiredValid = requiredValid && snap[index].isValid();
        }

        bool optionalValid = isValidOptional(looperRecordOverdub) && isValidOptional(looperStopPlay) &&
                             isValidOptional(looperUndo) && isValidOptional(looperClear);
        for (size_t index = 0; index < manager_limits::kStompCount; ++index)
        {
            optionalValid = optionalValid && isValidOptional(stompOn[index]) &&
                            isValidOptional(stompOff[index]);
        }

        if (!requiredValid || !optionalValid)
        {
            return ConfigError::InvalidMessage;
        }

        for (size_t index = 0; index < manager_limits::kStompCount; ++index)
        {
            if (stompOn[index].isValid() != stompOff[index].isValid())
            {
                return ConfigError::StompUnconfigured;
            }
        }
        return ConfigError::None;
    }
};

/** @brief NeoPixel patterns for each LED state. Every pattern defaults to off. */
struct PatternMap
{
    NeoPixelPattern snapActive[manager_limits::kSnapCount];  ///< One per snap.
    NeoPixelPattern snapPassive;                             ///< Shared by inactive groups.
    NeoPixelPattern looperEmpty;
    NeoPixelPattern looperRecording;
    NeoPixelPattern looperPlaying;
    NeoPixelPattern looperOverdubbing;
    NeoPixelPattern looperStopped;
    NeoPixelPattern stompOn[manager_limits::kStompCount];  ///< Shown while the stomp is on.

    PatternMap();
};

/** @brief A value target: one MIDI control change with a range. */
struct ValueParameter
{
    static constexpr uint8_t kDefaultChannel = UINT8_MAX;  ///< Use MidiMap::channel.

    char label = '?';          ///< Single display character.
    uint8_t controller = 0;    ///< CC number, 0 to 127.
    uint8_t minimumValue = 0;  ///< 0 to 127.
    uint8_t maximumValue = 100;  ///< minimumValue to 127.
    uint8_t step = 1;          ///< Change per encoder step, at least 1.
    uint8_t value = 0;         ///< Current value, within the range. Updated by ValueManager.
    uint8_t channel = kDefaultChannel;  ///< 0 to 15, or kDefaultChannel.
};
