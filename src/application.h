/**
 * @file application.h
 * @brief Owns and wires every controller component for a chosen configuration.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <utility>

#include <TM1637Display.h>

#include "control_hardware.h"
#include "display.h"
#include "midi.h"
#include "midi_controller.h"
#include "neopixel_manager.h"

/** @brief Outcome of ApplicationBase::begin(). */
enum class ApplicationResult : uint8_t
{
    Ok,
    DisplayFailed,      ///< Display rejected its settings. No error can be shown.
    StripFailed,        ///< Strip could not be started or divided into subsets.
    MidiFailed,         ///< USB MIDI interface could not be registered.
    ControlFailed,      ///< A control rejected its settings.
    ConfigurationError  ///< MidiController rejected the configuration. See configError().
};

/**
 * @brief Configuration independent interface of the controller.
 *
 * Non-blocking and heap-free. Call begin() once from setup(), then update() every loop()
 * iteration. On failure an error code is latched on the display (see kErrorCodeBase) and
 * update() does nothing. Not interrupt-safe.
 */
class ApplicationBase
{
public:
    /** @brief Display code for startup failures: kErrorCodeBase + ApplicationResult. */
    static constexpr uint8_t kErrorCodeBase = 20;

    virtual ~ApplicationBase() = default;

    /** @brief Start all components and validate the configuration. Call once. */
    virtual ApplicationResult begin() = 0;

    /** @brief Run the controller at most once per the configured update interval. */
    virtual void update() = 0;

    /** @brief Configuration error from MidiController, or None. */
    virtual ConfigError configError() const = 0;
};

/**
 * @brief The complete controller for one compile-time configuration.
 *
 * @tparam Configuration A configuration type such as config::Pico. It provides the pins,
 *         timing, message maps and LED maps used to build the controller. The number of
 *         control buttons (kControlButtonCount) and strips (kStripCount) is taken from it.
 *         Each is at least 1, and kStripCount is at most NeoPixelManager::kMaximumSubsets.
 *
 * @note Construct with static storage duration, after core start-up (for example a function
 *       local static in setup()). Not copyable.
 */
template <typename Configuration>
class Application final : public ApplicationBase
{
public:
    Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    ApplicationResult begin() override;
    void update() override;
    ConfigError configError() const override;

private:
    static constexpr size_t kFixedControlCount = 2;  ///< Encoder switch and encoder.
    static constexpr size_t kControlCount = Configuration::kControlButtonCount + kFixedControlCount;

    static_assert(Configuration::kControlButtonCount > 0, "At least one control button is required");
    static_assert(Configuration::kStripCount > 0, "At least one strip is required");
    static_assert(Configuration::kStripCount <= NeoPixelManager::kMaximumSubsets,
                  "More strips than NeoPixelManager subsets");
    static_assert(Configuration::kUpdateIntervalMilliseconds > 0,
                  "Update interval must be positive");

    template <size_t... Indices>
    explicit Application(std::index_sequence<Indices...>);

    static ControlButton makeControlButton(uint8_t pin, const ControlButtonActions& actions);

    ApplicationResult fail(ApplicationResult result);
    ApplicationResult startStrip();
    ApplicationResult startControls();
    void collectControls();
    MidiControllerConfig makeControllerConfig();

    TM1637Display displayDriver_;
    Tm1637StatusDisplay display_;
    NeoPixelStrip<Configuration::kNeoPixelDataPin,
                  Configuration::kStripLength * Configuration::kStripCount>
        strip_;
    MidiUsb midi_;
    MidiMap midiMap_;
    PatternMap patternMap_;
    ValueParameter valueParameters_[Configuration::kValueParameterCount];
    ControlButton controlButtons_[Configuration::kControlButtonCount];
    ControlButton encoderSwitch_;
    ControlEncoder encoder_;
    Control* controls_[kControlCount];
    MidiController controller_;

    bool started_;
    uint32_t lastUpdateMilliseconds_;
    ConfigError configError_;
};

// Template implementation

template <typename Configuration>
Application<Configuration>::Application()
    : Application(std::make_index_sequence<Configuration::kControlButtonCount>{})
{
}

template <typename Configuration>
template <size_t... Indices>
Application<Configuration>::Application(std::index_sequence<Indices...>)
    : displayDriver_(Configuration::kDisplayClockPin, Configuration::kDisplayDataPin),
      display_(displayDriver_, Configuration::kDisplayHangMilliseconds,
               Configuration::kDisplayBrightness),
      strip_(),
      midi_(Configuration::kProductName),
      midiMap_(Configuration::makeMidiMap()),
      patternMap_(Configuration::makePatternMap()),
      valueParameters_{},
      controlButtons_{makeControlButton(Configuration::kControlButtonPins[Indices],
                                        Configuration::kControlButtonActions[Indices])...},
      encoderSwitch_(Configuration::kEncoderSwitchPin, ControlAction::ValueDisplay,
                     ControlAction::None, ControlAction::ValueToggle),
      encoder_(Configuration::kEncoderDataPin, Configuration::kEncoderClockPin),
      controls_{},
      controller_(makeControllerConfig()),
      started_(false),
      lastUpdateMilliseconds_(0),
      configError_(ConfigError::None)
{
    // MidiController only stores the controls_ address here and reads it in begin().
    collectControls();
    Configuration::makeValueParameters(valueParameters_);
}

template <typename Configuration>
ControlButton Application<Configuration>::makeControlButton(uint8_t pin,
                                                            const ControlButtonActions& actions)
{
    return ControlButton(pin, actions.actionPressed, actions.actionShort, actions.actionLong);
}

template <typename Configuration>
void Application<Configuration>::collectControls()
{
    size_t next = 0;
    for (ControlButton& controlButton : controlButtons_)
    {
        controls_[next++] = &controlButton;
    }
    controls_[next++] = &encoderSwitch_;
    controls_[next++] = &encoder_;
}

template <typename Configuration>
MidiControllerConfig Application<Configuration>::makeControllerConfig()
{
    return MidiControllerConfig{midi_,
                                strip_,
                                display_,
                                midiMap_,
                                patternMap_,
                                controls_,
                                kControlCount,
                                Configuration::kLedModes,
                                Configuration::kStripCount,
                                valueParameters_,
                                Configuration::kValueParameterCount,
                                Configuration::kPresetCount,
                                Configuration::kDefaultSnap,
                                Configuration::kSendModeMessage};
}

template <typename Configuration>
ApplicationResult Application<Configuration>::fail(ApplicationResult result)
{
    strip_.clear();
    strip_.write();
    // The failure is already latched; a display fault cannot be reported any further.
    display_.showError(static_cast<uint8_t>(kErrorCodeBase + static_cast<uint8_t>(result)));
    return result;
}

template <typename Configuration>
ApplicationResult Application<Configuration>::startStrip()
{
    if (strip_.begin() != NeoPixelResult::Ok)
    {
        return ApplicationResult::StripFailed;
    }
    for (size_t index = 0; index < Configuration::kStripCount; ++index)
    {
        NeoPixelManager::SubsetId subsetId = NeoPixelManager::kUnclaimed;
        if (strip_.addSubset(subsetId, Configuration::kStripLength) != NeoPixelResult::Ok ||
            subsetId != index)
        {
            return ApplicationResult::StripFailed;
        }
    }
    return ApplicationResult::Ok;
}

template <typename Configuration>
ApplicationResult Application<Configuration>::startControls()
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

template <typename Configuration>
ApplicationResult Application<Configuration>::begin()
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

template <typename Configuration>
void Application<Configuration>::update()
{
    if (!started_)
    {
        return;
    }
    const uint32_t now = millis();
    if (static_cast<uint32_t>(now - lastUpdateMilliseconds_) <
        Configuration::kUpdateIntervalMilliseconds)
    {
        return;
    }
    lastUpdateMilliseconds_ = now;
    controller_.update();
}

template <typename Configuration>
ConfigError Application<Configuration>::configError() const
{
    return configError_;
}
