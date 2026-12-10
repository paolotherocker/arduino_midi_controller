/**
 * @file config_pico.h
 * @brief Board configuration for the Raspberry Pi Pico: pins, optional hardware, timing,
 *        LED patterns and control actions.
 *
 * Header only. Pin numbers are GPIO numbers (arduino-pico core). Selected from config.h.
 * The MIDI message map, kMidiChannel and kNoPin come from config_common.h.
 *
 * A board header must define, in namespace config:
 * kProductName, kHasDisplay, kHasEncoder, kDisplayClockPin, kDisplayDataPin,
 * kDisplayBrightness, kDisplayHangMilliseconds, kNeoPixelDataPin, kControlButtonCount,
 * kControlButtonPins, kControlButtonActions, kEncoderClockPin, kEncoderDataPin,
 * kEncoderSwitchPin, kStripLength, kStripCount, kLedModes, kUpdateIntervalMilliseconds,
 * kSendModeMessage, kDefaultSnap, kPresetCount, kValueParameterCount, makePatternMap()
 * and makeValueParameters().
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
    constexpr uint8_t kPresetCount = 8;
    constexpr size_t kValueParameterCount = 1; ///< Encoder value targets. 0 when no encoder.

    /** @brief Build the LED pattern map. */
    inline PatternMap makePatternMap()
    {
        constexpr float kWaveSpread = 1.0f;
        constexpr float kWavePhase = 0.0f;
        auto wave = [&](const CRGB &tail, const CRGB &peak, uint32_t periodMilliseconds)
        {
            return NeoPixelPattern::wave(tail, peak, periodMilliseconds, kWavePhase, kWaveSpread);
        };

        constexpr uint32_t tSlow = 4000;
        constexpr uint32_t tFast = 2000;

        constexpr auto redPeak = CRGB(60, 0, 0);
        constexpr auto redTail = CRGB(6, 0, 0);
        constexpr auto greenPeak = CRGB(0, 60, 0);
        constexpr auto greenTail = CRGB(0, 6, 0);
        constexpr auto bluePeak = CRGB(0, 0, 60);
        constexpr auto blueTail = CRGB(0, 0, 6);
        constexpr auto purplePeak = CRGB(20, 0, 40);
        constexpr auto purpleTail = CRGB(2, 0, 4);
        constexpr auto pinkPeak = CRGB(50, 0, 10);
        constexpr auto pinkTail = CRGB(5, 0, 1);

        PatternMap map;

        // Snaps 1 to 4: blue, purple, red, pink. Snaps 5 to 8 repeat the colours.
        map.snapActive[0] = wave(blueTail, bluePeak, tSlow);
        map.snapActive[1] = wave(purpleTail, purplePeak, tFast);
        map.snapActive[2] = wave(redTail, redPeak, tSlow);
        map.snapActive[3] = wave(pinkTail, pinkPeak, tFast);
        map.snapActive[4] = wave(blueTail, bluePeak, tSlow);
        map.snapActive[5] = wave(purpleTail, purplePeak, tFast);
        map.snapActive[6] = wave(redTail, redPeak, tSlow);
        map.snapActive[7] = wave(pinkTail, pinkPeak, tFast);
        map.snapPassive = NeoPixelPattern::off();

        map.looperEmpty = NeoPixelPattern::off();
        map.looperRecording = wave(redTail, redPeak, tFast);
        map.looperPlaying = wave(CRGB(3, 3, 0), CRGB(30, 30, 0), tFast);
        map.looperOverdubbing = wave(redTail, redPeak, tFast);
        map.looperStopped = NeoPixelPattern::solid(CRGB(0, 40, 0));

        map.stompOn[0] = NeoPixelPattern::solid(greenPeak);
        map.stompOn[1] = NeoPixelPattern::solid(greenPeak);
        map.stompOn[2] = NeoPixelPattern::solid(greenPeak);
        map.stompOn[3] = NeoPixelPattern::solid(greenPeak);
        return map;
    }

    /**
     * @brief Set the initial encoder value targets.
     * @param parameters Array of at least kValueParameterCount entries (at least one is always allocated).
     */
    inline void makeValueParameters(ValueParameter *parameters)
    {
        parameters[0].label = 'V';
        parameters[0].controller = 7;
        parameters[0].minimumValue = 0;
        parameters[0].maximumValue = 127;
        parameters[0].step = 1;
        parameters[0].value = 100;
    }
} // namespace config
