/**
 * @file config_common.h
 * @brief Definitions shared by every board configuration: the unfitted pin marker and the
 *        MIDI message map.
 *
 * Header only. The MIDI map is a compile-time constant stored in flash. It is the same for
 * all boards, so boards do not redefine it.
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

    /** @brief MIDI message map, evaluated at compile time. */
    inline constexpr MidiMap kMidiMap = []() constexpr
    {
        MidiMap map;

        auto controlChange = [&](uint8_t controller, uint8_t value)
        {
            return MidiMessage::controlChange(kMidiChannel, controller, value);
        };

        map.channel = kMidiChannel;

        map.snapMode = controlChange(20, 1);
        map.snap[0] = controlChange(21, 1);
        map.snap[1] = controlChange(22, 1);
        map.snap[2] = controlChange(23, 1);
        map.snap[3] = controlChange(24, 1);
        map.snap[4] = controlChange(25, 1);
        map.snap[5] = controlChange(26, 1);
        map.snap[6] = controlChange(27, 1);
        map.snap[7] = controlChange(28, 1);

        map.presetMode = controlChange(20, 1);
        map.presetUp = controlChange(30, 1);
        map.presetDown = controlChange(31, 1);

        map.looperRecordOverdub = controlChange(85, 1);
        map.looperStopPlay = controlChange(86, 1);
        map.looperClear = controlChange(87, 1);
        map.looperUndo = controlChange(88, 1);

        uint8_t stompOn = 127;
        uint8_t stompOff = 1;

        map.stompOn[0] = controlChange(111, stompOn);
        map.stompOff[0] = controlChange(111, stompOff);
        map.stompOn[1] = controlChange(112, stompOn);
        map.stompOff[1] = controlChange(112, stompOff);
        map.stompOn[2] = controlChange(113, stompOn);
        map.stompOff[2] = controlChange(113, stompOff);
        map.stompOn[3] = controlChange(114, stompOn);
        map.stompOff[3] = controlChange(114, stompOff);

        return map;
    }();
} // namespace config
