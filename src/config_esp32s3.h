/**
 * @file config_esp32s3.h
 * @brief Board configuration for the ESP32-S3: two footswitches, a pairing
 *        button and two single NeoPixels. No display, encoder or preset buttons.
 *
 * Header only. Pin numbers are GPIO numbers (arduino-esp32 core). Selected from config.h.
 * The MIDI message map, kMidiChannel and kNoPin come from config_common.h.
 * See config_pico.h for the list of names a board header must define. kBluetoothName and
 * kBluetoothPairingWindowMilliseconds are used only when kHasBluetooth is true. USB and Bluetooth can be used together.
 *
 * Footswitch 1 selects snap 1 or 2 and footswitch 2 selects snap 3 or 4, as on the Pico.
 * Each footswitch has one LED that shows blue for the first snap of its pair and purple for
 * the second.
 *
 * Holding the button on pin 5 opens the Bluetooth pairing window, and holding it again closes
 * it. While it is open both LEDs flash cyan. New hosts can only bond during the window, which
 * also closes after the configured time or at the next other control action.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "config_common.h"
#include "control_hardware.h"
#include "manager_config.h"

namespace config
{
    constexpr const char *kProductName = "ESP32-S3 Midi Controller"; ///< USB product string.

    constexpr bool kHasUsb = true;                                     ///< Send and receive over USB MIDI.
    constexpr bool kHasBluetooth = true;                               ///< Send and receive over Bluetooth MIDI.
    constexpr const char *kBluetoothName = "ESP32-S3 Midi Controller"; ///< Name shown to Bluetooth hosts.
    constexpr uint32_t kBluetoothPairingWindowMilliseconds = 30000;    ///< How long a pairing press lets new hosts bond.

    // Optional hardware
    constexpr bool kHasDisplay = false; ///< No display fitted.
    constexpr bool kHasEncoder = false; ///< No encoder fitted.

    // Pins
    constexpr uint8_t kDisplayDataPin = kNoPin;
    constexpr uint8_t kDisplayClockPin = kNoPin;
    constexpr uint8_t kNeoPixelDataPin = 7; ///< WS2812 data.

    constexpr uint8_t kEncoderClockPin = kNoPin;
    constexpr uint8_t kEncoderDataPin = kNoPin;
    constexpr uint8_t kEncoderSwitchPin = kNoPin;

    constexpr size_t kControlButtonCount = 3;
    constexpr uint8_t kControlButtonPins[kControlButtonCount] = {1, 2, 5}; ///< Active low.

    // LEDs
    constexpr size_t kStripLength = 1; ///< Pixels per strip.
    constexpr size_t kStripCount = 2;  ///< Strips, chained on one data pin.

    /** @brief LED mode of each strip, in chain order. */
    constexpr LedMode kLedModes[kStripCount] = {
        LedMode::Snap5And6,
        LedMode::Snap7And8,
    };

    /** @brief Actions of each control button as {pressed, short release, long press}. */
    constexpr ControlButtonActions kControlButtonActions[kControlButtonCount] = {
        {ControlAction::None, ControlAction::Snap5And6, ControlAction::None},
        {ControlAction::None, ControlAction::Snap7And8, ControlAction::None},
        {ControlAction::None, ControlAction::None, ControlAction::BluetoothPairing}, // Hold to pair.
    };

    // Behaviour
    constexpr uint32_t kUpdateIntervalMilliseconds = 1; ///< Minimum time between updates.
    constexpr uint8_t kDisplayBrightness = 0;           ///< Unused without a display.
    constexpr uint32_t kDisplayHangMilliseconds = 500;  ///< Unused without a display.
    constexpr bool kSendModeMessage = false;            ///< Send the snap mode message before each snap.
    constexpr uint8_t kDefaultSnap = 5;                 ///< 1 to 8.
    constexpr uint8_t kPresetCount = 8;                 ///< 1 to 99. Unused without preset buttons.
    constexpr size_t kValueParameterCount = 0;          ///< Encoder value targets. 0 when no encoder.

    /** @brief Colours used by kPatternMap. */
    namespace pattern_style
    {
        constexpr auto kSnapPattern1 =
            NeoPixelPattern::pulse(CRGB(0, 0, 120), CRGB(0, 20, 100), 3000); // Pulsing Blue
        constexpr auto kSnapPattern2 =
            NeoPixelPattern::pulse(CRGB(40, 0, 80), CRGB(60, 0, 60), 3000); // Pulsing Purple
    } // namespace pattern_style

    /** @brief LED pattern map, evaluated at compile time. Unlisted patterns are off. */
    inline constexpr PatternMap kPatternMap = []() constexpr
    {
        using namespace pattern_style;
        PatternMap map;

        // Snaps 1 and 3 are blue, snaps 2 and 4 are purple. Snaps 5 to 8 are not selectable.
        map.snapActive[0] = kSnapPattern1;
        map.snapActive[1] = kSnapPattern2;
        map.snapActive[2] = kSnapPattern1;
        map.snapActive[3] = kSnapPattern2;
        map.snapActive[4] = kSnapPattern1;
        map.snapActive[5] = kSnapPattern2;
        map.snapActive[6] = kSnapPattern1;
        map.snapActive[7] = kSnapPattern2;
        map.bluetoothPairing = NeoPixelPattern::pulse(CRGB(0, 80, 80), CRGB(0, 0, 0), 300); // Flashing cyan
        return map;
    }();

    /**
     * @brief Set the initial encoder value targets.
     * @param parameters Array of at least one entry.
     * @note Not used without an encoder. Kept constexpr so that config.h can check it.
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
