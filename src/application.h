/**
 * @file application.h
 * @brief Owns and wires every controller component for the board selected in config.h.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <type_traits>
#include <utility>

#include "config.h"
#include "control_hardware.h"
#include "display.h"
#include "midi.h"
#include "midi_controller.h"
#include "neopixel_manager.h"

/** @brief Outcome of Application::begin(). */
enum class ApplicationResult : uint8_t
{
    Ok,
    DisplayFailed,     ///< Display rejected its settings. No error can be shown.
    StripFailed,       ///< Strip could not be started or divided into subsets.
    MidiFailed,        ///< USB MIDI interface could not be registered.
    ControlFailed,     ///< A control rejected its settings.
    ConfigurationError ///< MidiController rejected the configuration. See configError().
};

/**
 * @brief The complete controller for the board selected in config.h.
 *
 * Non-blocking and heap-free. Call begin() once from setup(), then update() every loop()
 * iteration. On failure an error code is latched on the display (see kErrorCodeBase) and
 * update() does nothing. Not interrupt-safe. A board without a display or encoder simply
 * does not register them. The MIDI map and the LED pattern map are the compile-time
 * constants config::kMidiMap and config::kPatternMap, stored in flash.
 *
 * @note Construct with static storage duration, after core start-up (for example a function
 *       local static in setup()). Not copyable.
 */
class Application final
{
public:
    /** @brief Display code for startup failures: kErrorCodeBase + ApplicationResult. */
    static constexpr uint8_t kErrorCodeBase = 20;

    Application();

    Application(const Application &) = delete;
    Application &operator=(const Application &) = delete;

    /** @brief Start all components and validate the configuration. Call once. */
    ApplicationResult begin();

    /** @brief Run the controller at most once per the configured update interval. */
    void update();

    /** @brief Configuration error from MidiController, or None. */
    ConfigError configError() const;

private:
    static constexpr size_t kEncoderControlCount = config::kHasEncoder ? 2 : 0;
    static constexpr size_t kControlCount = config::kControlButtonCount + kEncoderControlCount;
    static constexpr size_t kValueParameterCapacity =
        config::kValueParameterCount > 0 ? config::kValueParameterCount : 1;

    using StatusDisplay = std::conditional_t<config::kHasDisplay, Tm1637Panel, NullDisplay>;

    template <size_t... Indices>
    explicit Application(std::index_sequence<Indices...>);

    static ControlButton makeControlButton(uint8_t pin, const ControlButtonActions &actions);

    ApplicationResult fail(ApplicationResult result);
    ApplicationResult startStrip();
    ApplicationResult startControls();
    void collectControls();
    MidiControllerConfig makeControllerConfig();

    StatusDisplay display_;
    NeoPixelStrip<config::kNeoPixelDataPin, config::kStripLength * config::kStripCount> strip_;
    MidiUsb midi_;
    ValueParameter valueParameters_[kValueParameterCapacity];
    ControlButton controlButtons_[config::kControlButtonCount];
    ControlButton encoderSwitch_; ///< Constructed on every board, only used if kHasEncoder.
    ControlEncoder encoder_;      ///< Constructed on every board, only used if kHasEncoder.
    Control *controls_[kControlCount];
    MidiController controller_;

    bool started_;
    uint32_t lastUpdateMilliseconds_;
    ConfigError configError_;
};
