/**
 * @file config_common.h
 * @brief Definitions shared by every board configuration: the unfitted pin marker and the
 *        MIDI message map.
 *
 * Header only. The MIDI map is the same for all boards, so boards do not redefine it.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "manager_config.h"
#include "midi.h"

namespace config
{
/** @brief Pin value for hardware that is not fitted. */
constexpr uint8_t kNoPin = UINT8_MAX;

/** @brief MIDI channel used by every message, zero-based, 0 to 15. */
constexpr uint8_t kMidiChannel = 0;

namespace detail
{
constexpr uint8_t kSnapController = 24;
constexpr uint8_t kPresetController = 20;
constexpr uint8_t kLooperController = 25;
constexpr uint8_t kStompFirstController = 26;
constexpr uint8_t kStompOnValue = 127;
constexpr uint8_t kStompOffValue = 0;
}  // namespace detail

/** @brief Build the MIDI message map. */
inline MidiMap makeMidiMap()
{
    MidiMap map;
    map.channel = kMidiChannel;
    for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
    {
        map.snap[index] = MidiMessage::controlChange(
            kMidiChannel, detail::kSnapController, static_cast<uint8_t>(index + 1));
    }
    map.snapMode = MidiMessage::controlChange(kMidiChannel, detail::kSnapController, 0);
    map.presetUp = MidiMessage::controlChange(kMidiChannel, detail::kPresetController, 1);
    map.presetDown = MidiMessage::controlChange(kMidiChannel, detail::kPresetController, 2);
    map.presetMode = MidiMessage::controlChange(kMidiChannel, detail::kPresetController, 0);
    map.looperRecordOverdub = MidiMessage::controlChange(kMidiChannel, detail::kLooperController, 1);
    map.looperStopPlay = MidiMessage::controlChange(kMidiChannel, detail::kLooperController, 2);
    map.looperClear = MidiMessage::controlChange(kMidiChannel, detail::kLooperController, 3);
    map.looperUndo = MidiMessage::controlChange(kMidiChannel, detail::kLooperController, 4);
    for (size_t index = 0; index < manager_limits::kStompCount; ++index)
    {
        const uint8_t controller = static_cast<uint8_t>(detail::kStompFirstController + index);
        map.stompOn[index] =
            MidiMessage::controlChange(kMidiChannel, controller, detail::kStompOnValue);
        map.stompOff[index] =
            MidiMessage::controlChange(kMidiChannel, controller, detail::kStompOffValue);
    }
    return map;
}
}  // namespace config
