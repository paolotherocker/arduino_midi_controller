/**
 * @file application.cpp
 * @brief Implementation of Application.
 */
#include "application.h"

template <size_t... Indices>
Application::Application(std::index_sequence<Indices...>)
    : display_(config::kDisplayClockPin,
               config::kDisplayDataPin,
               config::kDisplayHangMilliseconds,
               config::kDisplayBrightness),
      strip_(),
      usb_(config::kProductName),
#if defined(ARDUINO_ARCH_ESP32)
      bluetooth_(config::kBluetoothName, config::kBluetoothPairingWindowMilliseconds),
#endif
      midiDevices_{},
      midi_(midiDevices_, kMidiDeviceCount),
      valueParameters_{},
      controlButtons_{makeControlButton(config::kControlButtonPins[Indices],
                                        config::kControlButtonActions[Indices])...},
      // Constructors only store the pins. Pins are configured by begin(), which is skipped
      // for absent hardware.
      encoderSwitch_(config::kEncoderSwitchPin,
                     ControlAction::ValueDisplay,
                     ControlAction::None,
                     ControlAction::ValueToggle),
      encoder_(config::kEncoderDataPin, config::kEncoderClockPin),
      controls_{},
      controller_(makeControllerConfig()),
      started_(false),
      lastUpdateMilliseconds_(0)
{
    // MidiController only stores the controls_ address here and reads it in begin().
    collectControls();
    collectMidiDevices();
    config::makeValueParameters(valueParameters_);
}

Application::Application() : Application(std::make_index_sequence<config::kControlButtonCount>{})
{
}

ControlButton Application::makeControlButton(uint8_t pin, const ControlButtonActions &actions)
{
    return ControlButton(pin, actions.actionPressed, actions.actionShort, actions.actionLong);
}

void Application::collectControls()
{
    size_t next = 0;
    for (ControlButton &controlButton : controlButtons_)
    {
        controls_[next++] = &controlButton;
    }
    if constexpr (config::kHasEncoder)
    {
        controls_[next++] = &encoderSwitch_;
        controls_[next++] = &encoder_;
    }
}

void Application::collectMidiDevices()
{
    size_t next = 0;
    if constexpr (config::kHasUsb)
    {
        midiDevices_[next++] = &usb_;
    }
#if defined(ARDUINO_ARCH_ESP32)
    if constexpr (config::kHasBluetooth)
    {
        midiDevices_[next++] = &bluetooth_;
    }
#endif
}

MidiPairing *Application::selectPairing()
{
#if defined(ARDUINO_ARCH_ESP32)
    if constexpr (config::kHasBluetooth)
    {
        return &bluetooth_;
    }
#endif
    return nullptr;
}

MidiControllerConfig Application::makeControllerConfig()
{
    return MidiControllerConfig{midi_,
                                strip_,
                                display_,
                                config::kMidiMap,
                                config::kPatternMap,
                                controls_,
                                kControlCount,
                                config::kLedModes,
                                config::kStripCount,
                                valueParameters_,
                                config::kValueParameterCount,
                                config::kPresetCount,
                                config::kDefaultSnap,
                                config::kSendModeMessage,
                                selectPairing()};
}

bool Application::startStrip()
{
    if (!strip_.begin())
    {
        return false;
    }
    for (size_t index = 0; index < config::kStripCount; ++index)
    {
        NeoPixelManager::SubsetId subsetId = NeoPixelManager::kUnclaimed;
        if (!strip_.addSubset(subsetId, config::kStripLength) || subsetId != index)
        {
            return false;
        }
    }
    return true;
}

bool Application::startControls()
{
    for (Control *control : controls_)
    {
        if (!control->begin())
        {
            return false;
        }
    }
    return true;
}

bool Application::begin()
{
    if (!display_.begin())
    {
        return false;
    }
    // Transports start first so they are ready before a host connects.
    if (!midi_.begin())
    {
        return false;
    }
    if (!startStrip() || !startControls())
    {
        return false;
    }
    if (!controller_.begin())
    {
        return false;
    }
    started_ = true;
    lastUpdateMilliseconds_ = millis();
    return true;
}

void Application::update()
{
    if (!started_)
    {
        return;
    }
    const uint32_t now = millis();
    if (static_cast<uint32_t>(now - lastUpdateMilliseconds_) < config::kUpdateIntervalMilliseconds)
    {
        return;
    }
    lastUpdateMilliseconds_ = now;
    controller_.update();
}
