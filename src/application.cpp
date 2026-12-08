/**
 * @file application.cpp
 * @brief Application implementation.
 */
#include "application.h"

namespace cfg = controller_config;

static_assert(cfg::kStripCount <= NeoPixelManager::kMaximumSubsets,
              "More strips than NeoPixelManager subsets");
static_assert(cfg::kStripCount == cfg::kFootSwitchCount, "One strip per foot switch");
static_assert(cfg::kFootSwitchCount == 4, "Foot switch members are listed explicitly");
static_assert(cfg::kUpdateIntervalMilliseconds > 0, "Update interval must be positive");

Application::Application()
    : displayDriver_(cfg::kDisplayClockPin, cfg::kDisplayDataPin),
      display_(displayDriver_, cfg::kDisplayHangMilliseconds, cfg::kDisplayBrightness),
      strip_(),
      midi_(cfg::kProductName),
      midiMap_(cfg::makeMidiMap()),
      patternMap_(cfg::makePatternMap()),
      valueParameters_{},
      footSwitches_{
          ControlButton(cfg::kFootSwitchPins[0], ControlAction::None, cfg::kFootSwitchActions[0]),
          ControlButton(cfg::kFootSwitchPins[1], ControlAction::None, cfg::kFootSwitchActions[1]),
          ControlButton(cfg::kFootSwitchPins[2], ControlAction::None, cfg::kFootSwitchActions[2]),
          ControlButton(cfg::kFootSwitchPins[3], ControlAction::None, cfg::kFootSwitchActions[3])},
      encoderSwitch_(cfg::kEncoderSwitchPin, ControlAction::ValueDisplay, ControlAction::None,
                     ControlAction::ValueToggle),
      presetUp_(cfg::kPresetUpPin, ControlAction::PresetUp),
      presetDown_(cfg::kPresetDownPin, ControlAction::PresetDown),
      encoder_(cfg::kEncoderDataPin, cfg::kEncoderClockPin),
      controls_{&footSwitches_[0], &footSwitches_[1], &footSwitches_[2], &footSwitches_[3],
                &encoderSwitch_,   &presetUp_,        &presetDown_,      &encoder_},
      controller_(makeControllerConfig()),
      started_(false),
      lastUpdateMilliseconds_(0),
      configError_(ConfigError::None)
{
    cfg::makeValueParameters(valueParameters_);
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
                                cfg::kLedModes,
                                cfg::kStripCount,
                                valueParameters_,
                                cfg::kValueParameterCount,
                                cfg::kPresetCount,
                                cfg::kDefaultSnap,
                                cfg::kSendModeMessage};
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
    for (size_t index = 0; index < cfg::kStripCount; ++index)
    {
        NeoPixelManager::SubsetId subsetId = NeoPixelManager::kUnclaimed;
        if (strip_.addSubset(subsetId, cfg::kStripLength) != NeoPixelResult::Ok ||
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
    if (static_cast<uint32_t>(now - lastUpdateMilliseconds_) < cfg::kUpdateIntervalMilliseconds)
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

Application& application()
{
    static Application instance;
    return instance;
}
