/**
 * @file config_pico.h
 * @brief config::Pico: compile-time configuration for the Raspberry Pi Pico (pins, timing,
 *        MIDI messages, LED patterns and actions).
 *
 * Header only. Pin numbers are GPIO numbers (arduino-pico core). Pass config::Pico as the
 * template argument of Application.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "control_hardware.h"
#include "manager_config.h"

namespace config
{
/** @brief Configuration for the Raspberry Pi Pico. All members are static. */
struct Pico
{
    Pico() = delete;

    // Hardware
    static constexpr const char* kProductName = "Pico Midi Controller";  ///< USB product string.

    static constexpr uint8_t kDisplayDataPin = 18;   ///< TM1637 DIO.
    static constexpr uint8_t kDisplayClockPin = 19;  ///< TM1637 CLK.
    static constexpr uint8_t kNeoPixelDataPin = 22;  ///< WS2812 data.

    static constexpr size_t kControlButtonCount = 6;
    static constexpr uint8_t kControlButtonPins[kControlButtonCount] = {6, 7, 8, 9, 10, 11};  ///< Active low.

    static constexpr uint8_t kEncoderClockPin = 2;
    static constexpr uint8_t kEncoderDataPin = 3;
    static constexpr uint8_t kEncoderSwitchPin = 4;  ///< Active low.

    static constexpr size_t kStripLength = 8;  ///< Pixels per strip.
    static constexpr size_t kStripCount = 4;   ///< Strips, chained on one data pin.

    // Behaviour
    static constexpr uint32_t kUpdateIntervalMilliseconds = 1;  ///< Minimum time between updates.
    static constexpr uint8_t kDisplayBrightness = 2;            ///< 0 to 7.
    static constexpr uint32_t kDisplayHangMilliseconds = 500;   ///< Value read-out time.
    static constexpr bool kSendModeMessage = false;  ///< Send the snap mode message before each snap.
    static constexpr uint8_t kDefaultSnap = 5;       ///< 1 to 8.
    static constexpr uint8_t kPresetCount = 8;
    static constexpr uint8_t kMidiChannel = 0;       ///< Zero-based, 0 to 15.

    /**
     * @brief Actions of each control button as {pressed, short release, long press}, in the
     *        order of kControlButtonPins.
     */
    static constexpr ControlButtonActions kControlButtonActions[kControlButtonCount] = {
        {ControlAction::None, ControlAction::Snap5And6, ControlAction::None},
        {ControlAction::None, ControlAction::Snap7And8, ControlAction::None},
        {ControlAction::None, ControlAction::Snap3And4, ControlAction::None},
        {ControlAction::None, ControlAction::Snap1And2, ControlAction::None},
        {ControlAction::PresetUp, ControlAction::None, ControlAction::None},
        {ControlAction::PresetDown, ControlAction::None, ControlAction::None},
    };

    /** @brief LED mode of each strip, in chain order. */
    static constexpr LedMode kLedModes[kStripCount] = {
        LedMode::Snap5And6,
        LedMode::Snap7And8,
        LedMode::Snap3And4,
        LedMode::Snap1And2,
    };

    static constexpr size_t kValueParameterCount = 1;

    /** @brief Build the MIDI message map. */
    static MidiMap makeMidiMap()
    {
        MidiMap map;
        map.channel = kMidiChannel;
        for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
        {
            map.snap[index] = controlChange(kSnapController, static_cast<uint8_t>(index + 1));
        }
        map.snapMode = controlChange(kSnapController, 0);
        map.presetUp = controlChange(kPresetController, 1);
        map.presetDown = controlChange(kPresetController, 2);
        map.presetMode = controlChange(kPresetController, 0);
        map.looperRecordOverdub = controlChange(kLooperController, 1);
        map.looperStopPlay = controlChange(kLooperController, 2);
        map.looperClear = controlChange(kLooperController, 3);
        map.looperUndo = controlChange(kLooperController, 4);
        for (size_t index = 0; index < manager_limits::kStompCount; ++index)
        {
            const uint8_t controller = static_cast<uint8_t>(kStompFirstController + index);
            map.stompOn[index] = controlChange(controller, kStompOnValue);
            map.stompOff[index] = controlChange(controller, kStompOffValue);
        }
        return map;
    }

    /** @brief Build the LED pattern map. */
    static PatternMap makePatternMap()
    {
        const NeoPixelPattern blue = wave(CRGB(0, 0, 6), CRGB(0, 0, 60), kSlowPeriodMilliseconds);
        const NeoPixelPattern purple =
            wave(CRGB(2, 0, 4), CRGB(20, 0, 40), kFastPeriodMilliseconds);
        const NeoPixelPattern red = wave(CRGB(6, 0, 0), CRGB(60, 0, 0), kSlowPeriodMilliseconds);
        const NeoPixelPattern pink = wave(CRGB(5, 0, 1), CRGB(50, 0, 10), kFastPeriodMilliseconds);
        const NeoPixelPattern recording =
            wave(CRGB(6, 0, 0), CRGB(60, 0, 0), kFastPeriodMilliseconds);

        PatternMap map;
        const NeoPixelPattern* const snapColours[manager_limits::kSnapCount] = {
            &blue, &purple, &red, &pink, &blue, &purple, &red, &pink};
        for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
        {
            map.snapActive[index] = *snapColours[index];
        }
        map.snapPassive = NeoPixelPattern::off();
        map.looperEmpty = NeoPixelPattern::off();
        map.looperStopped = NeoPixelPattern::solid(CRGB(0, 40, 0));
        map.looperPlaying = wave(CRGB(3, 3, 0), CRGB(30, 30, 0), kFastPeriodMilliseconds);
        map.looperRecording = recording;
        map.looperOverdubbing = recording;
        map.stompOn[0] = NeoPixelPattern::solid(CRGB(0, 50, 0));
        map.stompOn[1] = NeoPixelPattern::solid(CRGB(50, 25, 0));
        map.stompOn[2] = NeoPixelPattern::solid(CRGB(0, 40, 40));
        map.stompOn[3] = NeoPixelPattern::solid(CRGB(40, 0, 40));
        return map;
    }

    /** @brief Set the initial encoder value targets. */
    static void makeValueParameters(ValueParameter (&parameters)[kValueParameterCount])
    {
        parameters[0].label = 'V';
        parameters[0].controller = kVolumeController;
        parameters[0].minimumValue = 0;
        parameters[0].maximumValue = 127;
        parameters[0].step = 1;
        parameters[0].value = kVolumeInitial;
    }

private:
    static constexpr uint8_t kSnapController = 24;
    static constexpr uint8_t kPresetController = 20;
    static constexpr uint8_t kLooperController = 25;
    static constexpr uint8_t kStompFirstController = 26;
    static constexpr uint8_t kStompOnValue = 127;
    static constexpr uint8_t kStompOffValue = 0;
    static constexpr uint8_t kVolumeController = 7;
    static constexpr uint8_t kVolumeInitial = 100;

    static constexpr uint32_t kSlowPeriodMilliseconds = 4000;
    static constexpr uint32_t kFastPeriodMilliseconds = 2000;
    static constexpr float kWaveSpread = 1.0f;
    static constexpr float kWavePhase = 0.0f;

    static MidiMessage controlChange(uint8_t controller, uint8_t value)
    {
        return MidiMessage(MidiMessageType::ControlChange, kMidiChannel, controller, value);
    }

    static NeoPixelPattern wave(const CRGB& tail, const CRGB& peak, uint32_t periodMilliseconds)
    {
        return NeoPixelPattern::wave(tail, peak, periodMilliseconds, kWavePhase, kWaveSpread);
    }
};
}  // namespace config
