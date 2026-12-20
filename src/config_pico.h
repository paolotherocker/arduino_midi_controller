/**
 * @file config_pico.h
 * @brief Board configuration for the Raspberry Pi Pico: pins, optional hardware, timing,
 *        LED patterns and control actions.
 *
 * Header only. Pin numbers are GPIO numbers (arduino-pico core). Selected from config.h.
 * The MIDI message map, kMidiChannel and kNoPin come from config_common.h.
 *
 * A board header must define, in namespace config:
 * kProductName, kHasUsb, kHasBluetooth, kHasDisplay, kHasEncoder, kDisplayClockPin, kDisplayDataPin,
 * kDisplayBrightness, kDisplayHangMilliseconds, kNeoPixelDataPin, kControlButtonCount,
 * kControlButtonPins, kControlButtonActions, kEncoderClockPin, kEncoderDataPin,
 * kEncoderSwitchPin, kStripLength, kStripCount, kLedModes, kUpdateIntervalMilliseconds,
 * kSendModeMessage, kDefaultSnap, kPresetCount, kValueParameterCount, kPatternMap
 * and makeValueParameters().
 * kPatternMap is a constexpr PatternMap stored in flash. All its patterns must be valid.
 * makeValueParameters() is constexpr so that config.h can check its values.
 * Pins of absent hardware are config::kNoPin.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config_common.h"
#include "control_hardware.h"
#include "manager_config.h"

namespace config
{
    constexpr const char *kProductName = "Pico Midi Controller"; ///< USB product string.

    constexpr bool kHasUsb = true;        ///< Send and receive over USB MIDI.
    constexpr bool kHasBluetooth = false; ///< Bluetooth MIDI is not available on the Pico.

    // Optional hardware
    constexpr bool kHasDisplay = true; ///< TM1637 display fitted.
    constexpr bool kHasEncoder = true; ///< Rotary encoder and its switch fitted.

    // Pins
    constexpr uint8_t kDisplayDataPin = 18;  ///< TM1637 DIO.
    constexpr uint8_t kDisplayClockPin = 19; ///< TM1637 CLK.
    constexpr uint8_t kNeoPixelDataPin = 22; ///< WS2812 data.

    constexpr uint8_t kEncoderClockPin = 2;
    constexpr uint8_t kEncoderDataPin = 3;
    constexpr uint8_t kEncoderSwitchPin = 4; ///< Active low.

    constexpr size_t kControlButtonCount = 6;
    constexpr uint8_t kControlButtonPins[kControlButtonCount] = {6, 7, 8, 9, 10, 11}; ///< Active low.

    // LEDs
    constexpr size_t kStripLength = 8; ///< Pixels per strip.
    constexpr size_t kStripCount = 4;  ///< Strips, chained on one data pin.

    /** @brief LED mode of each strip, in chain order. */
    constexpr LedMode kLedModes[kStripCount] = {
        LedMode::Snap5And6,
        LedMode::Snap7And8,
        LedMode::Snap3And4,
        LedMode::Snap1And2,
    };

    /** @brief Actions of each control button as {pressed, short release, long press}. */
    constexpr ControlButtonActions kControlButtonActions[kControlButtonCount] = {
        {ControlAction::None, ControlAction::Snap5And6, ControlAction::None},
        {ControlAction::None, ControlAction::Snap7And8, ControlAction::None},
        {ControlAction::None, ControlAction::Snap3And4, ControlAction::None},
        {ControlAction::None, ControlAction::Snap1And2, ControlAction::None},
        {ControlAction::PresetUp, ControlAction::None, ControlAction::None},
        {ControlAction::PresetDown, ControlAction::None, ControlAction::None},
    };

    // Behaviour
    constexpr uint32_t kUpdateIntervalMilliseconds = 1; ///< Minimum time between updates.
    constexpr uint8_t kDisplayBrightness = 2;           ///< 0 to 7.
    constexpr uint32_t kDisplayHangMilliseconds = 500;  ///< Value read-out time.
    constexpr bool kSendModeMessage = false;            ///< Send the snap mode message before each snap.
    constexpr uint8_t kDefaultSnap = 5;                 ///< 1 to 8.
    constexpr uint8_t kPresetCount = 8;                 ///< 1 to 99.
    constexpr size_t kValueParameterCount = 1;          ///< Encoder value targets, 0 or 1. 0 when no encoder.

    /** @brief Colours and timings used by kPatternMap. */
    namespace pattern_style
    {
        constexpr float kWaveSpread = 1.0f; ///< Gaussian sigma in pixels, above 0, or kAutomaticSpread.
        constexpr float kWavePhaseDegrees = 0.0f;

        static_assert(kWaveSpread > 0.0f || kWaveSpread == NeoPixelPattern::kAutomaticSpread,
                      "Wave spread must be above 0 or kAutomaticSpread");

        constexpr uint32_t kSlowPeriodMilliseconds = 4000;
        constexpr uint32_t kFastPeriodMilliseconds = 2000;

        constexpr CRGB kRedPeak = CRGB(60, 0, 0);
        constexpr CRGB kRedTail = CRGB(6, 0, 0);
        constexpr CRGB kGreenPeak = CRGB(0, 60, 0);
        constexpr CRGB kBluePeak = CRGB(0, 0, 60);
        constexpr CRGB kBlueTail = CRGB(0, 0, 6);
        constexpr CRGB kPurplePeak = CRGB(20, 0, 40);
        constexpr CRGB kPurpleTail = CRGB(2, 0, 4);
        constexpr CRGB kPinkPeak = CRGB(50, 0, 10);
        constexpr CRGB kPinkTail = CRGB(5, 0, 1);
        constexpr CRGB kYellowPeak = CRGB(30, 30, 0);
        constexpr CRGB kYellowTail = CRGB(3, 3, 0);
        constexpr CRGB kStoppedGreen = CRGB(0, 40, 0);

        /** @brief Comet pattern with the shared spread and phase. */
        constexpr NeoPixelPattern wave(const CRGB &tailColour, const CRGB &peakColour,
                                       uint32_t periodMilliseconds)
        {
            return NeoPixelPattern::wave(tailColour, peakColour, periodMilliseconds,
                                         kWavePhaseDegrees, kWaveSpread);
        }
    } // namespace pattern_style

    /** @brief LED pattern map, evaluated at compile time. */
    inline constexpr PatternMap kPatternMap = []() constexpr
    {
        using namespace pattern_style;
        PatternMap map;

        // Snaps 1 to 4: blue, purple, red, pink. Snaps 5 to 8 repeat the colours.
        map.snapActive[0] = wave(kBlueTail, kBluePeak, kSlowPeriodMilliseconds);
        map.snapActive[1] = wave(kPurpleTail, kPurplePeak, kFastPeriodMilliseconds);
        map.snapActive[2] = wave(kRedTail, kRedPeak, kSlowPeriodMilliseconds);
        map.snapActive[3] = wave(kPinkTail, kPinkPeak, kFastPeriodMilliseconds);
        map.snapActive[4] = wave(kBlueTail, kBluePeak, kSlowPeriodMilliseconds);
        map.snapActive[5] = wave(kPurpleTail, kPurplePeak, kFastPeriodMilliseconds);
        map.snapActive[6] = wave(kRedTail, kRedPeak, kSlowPeriodMilliseconds);
        map.snapActive[7] = wave(kPinkTail, kPinkPeak, kFastPeriodMilliseconds);
        map.snapPassive = NeoPixelPattern::off();

        map.looperEmpty = NeoPixelPattern::off();
        map.looperRecording = wave(kRedTail, kRedPeak, kFastPeriodMilliseconds);
        map.looperPlaying = wave(kYellowTail, kYellowPeak, kFastPeriodMilliseconds);
        map.looperOverdubbing = wave(kRedTail, kRedPeak, kFastPeriodMilliseconds);
        map.looperStopped = NeoPixelPattern::solid(kStoppedGreen);

        map.stompOn[0] = NeoPixelPattern::solid(kGreenPeak);
        map.stompOn[1] = NeoPixelPattern::solid(kGreenPeak);
        map.stompOn[2] = NeoPixelPattern::solid(kGreenPeak);
        map.stompOn[3] = NeoPixelPattern::solid(kGreenPeak);
        return map;
    }();

    /**
     * @brief Set the initial encoder value targets.
     * @param parameters Array of at least kValueParameterCount entries (at least one is always allocated).
     * @note constexpr so that config.h can validate the values at compile time.
     */
    constexpr void makeValueParameters(ValueParameter *parameters)
    {
        parameters[0].label = 'V';
        parameters[0].controller = 7;
        parameters[0].minimumValue = 0;
        parameters[0].maximumValue = 127;
        parameters[0].step = 1;
        parameters[0].value = 100;
    }
} // namespace config
