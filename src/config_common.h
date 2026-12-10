/**
 * @file config_common.h
 * @brief Definitions shared by every board configuration: the unfitted pin marker and the
 *        MIDI message map.
 *
 * Header only. The MIDI map is a compile-time constant, validated by static_assert and stored
 * in flash. It is the same for all boards, so boards do not redefine it.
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

    /** @brief Controller numbers used by the map. */
    constexpr uint8_t kSnapCC = 24;
    constexpr uint8_t kPresetCC = 20;
    constexpr uint8_t kLooperCC = 25;
    constexpr uint8_t kStomp1CC = 26;
    constexpr uint8_t kStomp2CC = 27;
    constexpr uint8_t kStomp3CC = 28;
    constexpr uint8_t kStomp4CC = 29;

    /** @brief MIDI message map, evaluated at compile time. */
    inline constexpr MidiMap kMidiMap = []() constexpr
    {
        MidiMap map;

        auto controlChange = [&](uint8_t controller, uint8_t value)
        {
            return MidiMessage::controlChange(kMidiChannel, controller, value);
        };

        map.channel = kMidiChannel;

        map.snap[0] = controlChange(kSnapCC, 1);
        map.snap[1] = controlChange(kSnapCC, 2);
        map.snap[2] = controlChange(kSnapCC, 3);
        map.snap[3] = controlChange(kSnapCC, 4);
        map.snap[4] = controlChange(kSnapCC, 5);
        map.snap[5] = controlChange(kSnapCC, 6);
        map.snap[6] = controlChange(kSnapCC, 7);
        map.snap[7] = controlChange(kSnapCC, 8);
        map.snapMode = controlChange(kSnapCC, 0);

        map.presetUp = controlChange(kPresetCC, 1);
        map.presetDown = controlChange(kPresetCC, 2);
        map.presetMode = controlChange(kPresetCC, 0);

        map.looperRecordOverdub = controlChange(kLooperCC, 1);
        map.looperStopPlay = controlChange(kLooperCC, 2);
        map.looperClear = controlChange(kLooperCC, 3);
        map.looperUndo = controlChange(kLooperCC, 4);

        uint8_t stompOn = 127;
        uint8_t stompOff = 0;

        map.stompOn[0] = controlChange(kStomp1CC, stompOn);
        map.stompOn[1] = controlChange(kStomp2CC, stompOn);
        map.stompOn[2] = controlChange(kStomp3CC, stompOn);
        map.stompOn[3] = controlChange(kStomp4CC, stompOn);
        map.stompOff[0] = controlChange(kStomp1CC, stompOff);
        map.stompOff[1] = controlChange(kStomp2CC, stompOff);
        map.stompOff[2] = controlChange(kStomp3CC, stompOff);
        map.stompOff[3] = controlChange(kStomp4CC, stompOff);

        return map;
    }();

    static_assert(kMidiMap.validate() == ConfigError::None, "config::kMidiMap is invalid");
} // namespace config
