/**
 * @file application.cpp
 * @brief Implementation of Application.
 */
#include "application.h"

template <size_t... Indices>
Application::Application(std::index_sequence<Indices...>)
    : display_(board::kDisplayClockPin,
               board::kDisplayDataPin,
               board::kDisplayHangMilliseconds,
               board::kDisplayBrightness),
      strip_(),
      midi_(board::kProductName),
      midiMap_(board::makeMidiMap()),
      patternMap_(board::makePatternMap()),
      valueParameters_{},
      controlButtons_{makeControlButton(board::kControlButtonPins[Indices],
                                        board::kControlButtonActions[Indices])...},
      // Constructors only store the pins. Pins are configured by begin(), which is skipped
      // for absent hardware.
      encoderSwitch_(board::kEncoderSwitchPin,
                     ControlAction::ValueDisplay,
                     ControlAction::None,
                     ControlAction::ValueToggle),
      encoder_(board::kEncoderDataPin, board::kEncoderClockPin),
      controls_{},
      controller_(makeControllerConfig()),
      started_(false),
      lastUpdateMilliseconds_(0),
      configError_(ConfigError::None)
{
    // MidiController only stores the controls_ address here and reads it in begin().
    collectControls();
    board::makeValueParameters(valueParameters_);
}

Application::Application() : Application(std::make_index_sequence<board::kControlButtonCount>{})
{
}

ControlButton Application::makeControlButton(uint8_t pin, const ControlButtonActions& actions)
{
    return ControlButton(pin, actions.actionPressed, actions.actionShort, actions.actionLong);
}

void Application::collectControls()
{
    size_t next = 0;
    for (ControlButton& controlButton : controlButtons_)
    {
        controls_[next++] = &controlButton;
    }
    if constexpr (board::kHasEncoder)
    {
        controls_[next++] = &encoderSwitch_;
        controls_[next++] = &encoder_;
    }
}

MidiControllerConfig Application::makeControllerConfig()
{
    return MidiControllerConfig{midi_,
                                strip_,
                                display_,
                                midiMap_,
                                patternMap_,
                                controls_,
                                kControlCount,
                                board::kLedModes,
                                board::kStripCount,
                                valueParameters_,
                                board::kValueParameterCount,
                                board::kPresetCount,
                                board::kDefaultSnap,
                                board::kSendModeMessage};
}

ApplicationResult Application::fail(ApplicationResult result)
{
    strip_.clear();
    strip_.write();
    // The failure is already latched; a display fault cannot be reported any further.
    display_.showError(static_cast<uint8_t>(kErrorCodeBase + static_cast<uint8_t>(result)));
    return result;
}

ApplicationResult Application::startStrip()
{
    if (strip_.begin() != NeoPixelResult::Ok)
    {
        return ApplicationResult::StripFailed;
    }
    for (size_t index = 0; index < board::kStripCount; ++index)
    {
        NeoPixelManager::SubsetId subsetId = NeoPixelManager::kUnclaimed;
        if (strip_.addSubset(subsetId, board::kStripLength) != NeoPixelResult::Ok ||
            subsetId != index)
        {
            return ApplicationResult::StripFailed;
        }
    }
    return ApplicationResult::Ok;
}

ApplicationResult Application::startControls()
{
    for (Control* control : controls_)
    {
        if (control->begin() != ControlResult::Ok)
        {
            return ApplicationResult::ControlFailed;
        }
    }
    return ApplicationResult::Ok;
}

ApplicationResult Application::begin()
{
    if (display_.begin() != DisplayResult::Ok)
    {
        return ApplicationResult::DisplayFailed;
    }
    // USB MIDI is registered first so it is ready before the host enumerates the device.
    if (midi_.begin() != MidiResult::Ok)
    {
        return fail(ApplicationResult::MidiFailed);
    }
    ApplicationResult result = startStrip();
    if (result != ApplicationResult::Ok)
    {
        return fail(result);
    }
    result = startControls();
    if (result != ApplicationResult::Ok)
    {
        return fail(result);
    }
    configError_ = controller_.begin();
    if (configError_ != ConfigError::None)
    {
        // MidiController has already blanked the strip and shown its own error code.
        return ApplicationResult::ConfigurationError;
    }
    started_ = true;
    lastUpdateMilliseconds_ = millis();
    return ApplicationResult::Ok;
}

void Application::update()
{
    if (!started_)
    {
        return;
    }
    const uint32_t now = millis();
    if (static_cast<uint32_t>(now - lastUpdateMilliseconds_) < board::kUpdateIntervalMilliseconds)
    {
        return;
    }
    lastUpdateMilliseconds_ = now;
    controller_.update();
}

ConfigError Application::configError() const
{
    return configError_;
}
