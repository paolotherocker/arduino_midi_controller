/**
 * @file config.h
 * @brief Selects the board and validates its settings at compile time.
 *
 * Exactly one board header is included, chosen by the target core. Every board header
 * defines the same names in namespace config (see config_pico.h for the full list). Optional
 * hardware is switched off with kHasDisplay, kHasEncoder and kHasBluetooth.
 */
#pragma once

#include "config_common.h"

// The board is selected from the core being built. Add a branch for each new board header.
#if defined(ARDUINO_ARCH_ESP32)
#include "config_esp32s3.h"
#else
#include "config_pico.h"
#endif

namespace config
{
    /** @brief Upper and lower bounds that board settings are checked against. */
    namespace limits
    {
        constexpr uint8_t kMaximumPresetCount = 99;                  ///< Largest preset the display can show.
        constexpr uint8_t kMaximumDisplayBrightness = 7;             ///< TM1637 brightness range is 0 to 7.
        constexpr uint32_t kMaximumUpdateIntervalMilliseconds = 100; ///< Slowest allowed control polling period.
        constexpr size_t kMaximumValueParameterCount = 1;            ///< Entries initialised by makeValueParameters().
        constexpr uint8_t kMaximumDataByte = 127;                    ///< Largest MIDI data byte.
        constexpr size_t kMaximumPixelCount = UINT16_MAX;            ///< Largest strip NeoPixelStrip accepts.
    } // namespace limits
} // namespace config

static_assert(config::kHasUsb || config::kHasBluetooth, "At least one MIDI transport is required");
#if !defined(ARDUINO_ARCH_ESP32)
static_assert(!config::kHasBluetooth, "Bluetooth MIDI needs an ESP32 board");
#endif
static_assert(config::kControlButtonCount > 0, "At least one control button is required");
static_assert(config::kStripCount > 0, "At least one strip is required");
static_assert(config::kStripCount <= NeoPixelManager::kMaximumSubsets,
              "More strips than NeoPixelManager subsets");
static_assert(config::kUpdateIntervalMilliseconds > 0, "Update interval must be positive");
static_assert(!config::kHasDisplay ||
                  (config::kDisplayClockPin != config::kNoPin &&
                   config::kDisplayDataPin != config::kNoPin &&
                   config::kDisplayClockPin != config::kDisplayDataPin),
              "A fitted display needs two distinct pins");
static_assert(!config::kHasEncoder ||
                  (config::kEncoderClockPin != config::kNoPin &&
                   config::kEncoderDataPin != config::kNoPin &&
                   config::kEncoderSwitchPin != config::kNoPin &&
                   config::kEncoderClockPin != config::kEncoderDataPin),
              "A fitted encoder needs clock, data and switch pins");
static_assert(!config::kHasEncoder || config::kValueParameterCount > 0,
              "A fitted encoder needs at least one value parameter");

namespace config
{
    namespace map_check
    {
        /** @brief True if every element of the array reports isValid(). */
        template <typename Element, size_t Count>
        constexpr bool allValid(const Element (&elements)[Count])
        {
            for (size_t index = 0; index < Count; ++index)
            {
                if (!elements[index].isValid())
                {
                    return false;
                }
            }
            return true;
        }
    } // namespace map_check

    /** @brief Compile-time checks for the control table and the pin assignment. */
    namespace table_check
    {
        /** @return true if the action is one of the four value actions. */
        constexpr bool isValueAction(ControlAction action)
        {
            const uint8_t code = static_cast<uint8_t>(action);
            return code >= static_cast<uint8_t>(ControlAction::ValueUp) &&
                   code <= static_cast<uint8_t>(ControlAction::ValueDisplay);
        }

        /** @return true if any button reports a value action. */
        template <size_t Count>
        constexpr bool anyValueAction(const ControlButtonActions (&actions)[Count])
        {
            for (size_t index = 0; index < Count; ++index)
            {
                if (isValueAction(actions[index].actionPressed) ||
                    isValueAction(actions[index].actionShort) ||
                    isValueAction(actions[index].actionLong))
                {
                    return true;
                }
            }
            return false;
        }

        /** @return true if any button reports the action. */
        template <size_t Count>
        constexpr bool anyButtonReports(const ControlButtonActions (&actions)[Count], ControlAction action)
        {
            for (size_t index = 0; index < Count; ++index)
            {
                if (actions[index].actionPressed == action || actions[index].actionShort == action ||
                    actions[index].actionLong == action)
                {
                    return true;
                }
            }
            return false;
        }

        /** @brief Pin of every control, strip and display slot. Absent hardware is kNoPin. */
        struct PinList
        {
            uint8_t pins[kControlButtonCount + 6];
        };

        /** @return The pin list for the selected board. */
        constexpr PinList collectPins()
        {
            PinList list{};
            size_t next = 0;
            for (size_t index = 0; index < kControlButtonCount; ++index)
            {
                list.pins[next++] = kControlButtonPins[index];
            }
            list.pins[next++] = kNeoPixelDataPin;
            list.pins[next++] = kHasDisplay ? kDisplayClockPin : kNoPin;
            list.pins[next++] = kHasDisplay ? kDisplayDataPin : kNoPin;
            list.pins[next++] = kHasEncoder ? kEncoderClockPin : kNoPin;
            list.pins[next++] = kHasEncoder ? kEncoderDataPin : kNoPin;
            list.pins[next++] = kHasEncoder ? kEncoderSwitchPin : kNoPin;
            return list;
        }

        /** @return true if no pin other than kNoPin appears twice. */
        constexpr bool allDistinct(const PinList &list)
        {
            constexpr size_t count = sizeof(list.pins) / sizeof(list.pins[0]);
            for (size_t first = 0; first < count; ++first)
            {
                for (size_t second = first + 1; second < count; ++second)
                {
                    if (list.pins[first] != kNoPin && list.pins[first] == list.pins[second])
                    {
                        return false;
                    }
                }
            }
            return true;
        }
    } // namespace table_check

    /** @brief Compile-time checks for makeValueParameters(). */
    namespace value_check
    {
        constexpr size_t kCapacity = kValueParameterCount > 0 ? kValueParameterCount : 1;

        /** @return true if the parameter is within every documented range. */
        constexpr bool isValid(const ValueParameter &parameter)
        {
            return parameter.controller <= limits::kMaximumDataByte &&
                   parameter.minimumValue <= parameter.maximumValue &&
                   parameter.maximumValue <= limits::kMaximumDataByte &&
                   parameter.step >= 1 &&
                   parameter.value >= parameter.minimumValue &&
                   parameter.value <= parameter.maximumValue &&
                   (parameter.channel <= midi_limits::kMaximumChannel ||
                    parameter.channel == ValueParameter::kDefaultChannel);
        }

        /** @return true if every parameter set by makeValueParameters() is valid. */
        constexpr bool allValid()
        {
            ValueParameter parameters[kCapacity]{};
            makeValueParameters(parameters);
            for (size_t index = 0; index < kCapacity; ++index)
            {
                if (!isValid(parameters[index]))
                {
                    return false;
                }
            }
            return true;
        }
    } // namespace value_check
} // namespace config

static_assert(config::kDefaultSnap >= 1 && config::kDefaultSnap <= manager_limits::kSnapCount,
              "Default snap must be 1 to the snap count");
static_assert(config::kPresetCount >= 1 && config::kPresetCount <= config::limits::kMaximumPresetCount,
              "Preset count must be 1 to 99");
static_assert(config::kDisplayBrightness <= config::limits::kMaximumDisplayBrightness,
              "Display brightness must be 0 to 7");
static_assert(config::kDisplayHangMilliseconds > 0, "Display hang time must be positive");
static_assert(config::kStripLength > 0, "Strip length must be positive");
static_assert(config::kStripLength * config::kStripCount <= config::limits::kMaximumPixelCount,
              "Total pixel count must fit in 16 bits");
static_assert(config::table_check::allDistinct(config::table_check::collectPins()),
              "Two fitted pins share the same pin number");
static_assert(!config::table_check::anyValueAction(config::kControlButtonActions) ||
                  config::kValueParameterCount > 0,
              "A button value action needs at least one value parameter");
static_assert(config::kHasBluetooth ||
                  !config::table_check::anyButtonReports(config::kControlButtonActions, ControlAction::BluetoothPairing),
              "A Bluetooth pairing action needs kHasBluetooth");
static_assert(config::kUpdateIntervalMilliseconds <= config::limits::kMaximumUpdateIntervalMilliseconds,
              "Update interval must be at most 100 ms");
static_assert(config::kValueParameterCount <= config::limits::kMaximumValueParameterCount,
              "makeValueParameters() initialises only one value parameter");
static_assert(config::value_check::allValid(),
              "makeValueParameters(): a value parameter is out of range");

static_assert(config::kMidiMap.channel <= midi_limits::kMaximumChannel,
              "MIDI map default channel must be 0 to 15");
static_assert(config::map_check::allValid(config::kMidiMap.snap),
              "MIDI map: invalid snap message");
static_assert(config::kMidiMap.snapMode.isValid(), "MIDI map: invalid snapMode message");
static_assert(config::kMidiMap.presetUp.isValid(), "MIDI map: invalid presetUp message");
static_assert(config::kMidiMap.presetDown.isValid(), "MIDI map: invalid presetDown message");
static_assert(config::kMidiMap.presetMode.isValid(), "MIDI map: invalid presetMode message");
static_assert(config::kMidiMap.looperRecordOverdub.isValid(),
              "MIDI map: invalid looperRecordOverdub message");
static_assert(config::kMidiMap.looperStopPlay.isValid(),
              "MIDI map: invalid looperStopPlay message");
static_assert(config::kMidiMap.looperUndo.isValid(), "MIDI map: invalid looperUndo message");
static_assert(config::kMidiMap.looperClear.isValid(), "MIDI map: invalid looperClear message");
static_assert(config::map_check::allValid(config::kMidiMap.stompOn),
              "MIDI map: invalid stompOn message");
static_assert(config::map_check::allValid(config::kMidiMap.stompOff),
              "MIDI map: invalid stompOff message");

static_assert(config::map_check::allValid(config::kPatternMap.snapActive),
              "Pattern map: invalid snapActive pattern");
static_assert(config::kPatternMap.snapPassive.isValid(),
              "Pattern map: invalid snapPassive pattern");
static_assert(config::kPatternMap.looperEmpty.isValid(),
              "Pattern map: invalid looperEmpty pattern");
static_assert(config::kPatternMap.looperRecording.isValid(),
              "Pattern map: invalid looperRecording pattern");
static_assert(config::kPatternMap.looperPlaying.isValid(),
              "Pattern map: invalid looperPlaying pattern");
static_assert(config::kPatternMap.looperOverdubbing.isValid(),
              "Pattern map: invalid looperOverdubbing pattern");
static_assert(config::kPatternMap.looperStopped.isValid(),
              "Pattern map: invalid looperStopped pattern");
static_assert(config::kPatternMap.bluetoothPairing.isValid(),
              "Pattern map: invalid bluetoothPairing pattern");
static_assert(config::map_check::allValid(config::kPatternMap.stompOn),
              "Pattern map: invalid stompOn pattern");

#if defined(ARDUINO_ARCH_ESP32)
static_assert(!config::kHasBluetooth || config::kBluetoothPairingWindowMilliseconds > 0,
              "Bluetooth pairing window must be positive");
#endif
