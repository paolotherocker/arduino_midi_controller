/**
 * @file application.h
 * @brief Owns and wires every controller component. Entry point for the sketch.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include <TM1637Display.h>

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
    DisplayFailed,      ///< Display rejected its settings. No error can be shown.
    StripFailed,        ///< Strip could not be started or divided into subsets.
    MidiFailed,         ///< USB MIDI interface could not be registered.
    ControlFailed,      ///< A control rejected its settings.
    ConfigurationError  ///< MidiController rejected the configuration. See Application::configError().
};

/**
 * @brief The complete controller: hardware, configuration and MidiController.
 *
 * Non-blocking and heap-free. Call begin() once from setup(), then update() every loop()
 * iteration. On failure an error code is latched on the display (see kErrorCodeBase) and
 * update() does nothing. Not interrupt-safe.
 */
class Application
{
public:
    /** @brief Display code for startup failures: kErrorCodeBase + ApplicationResult. */
    static constexpr uint8_t kErrorCodeBase = 20;

    Application();

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

    /** @brief Start all components and validate the configuration. Call once. */
    ApplicationResult begin();

    /** @brief Run the controller at most once per kUpdateIntervalMilliseconds. */
    void update();

    /** @brief Configuration error from MidiController, or None. */
    ConfigError configError() const;

private:
    static constexpr size_t kControlCount = controller_config::kFootSwitchCount + 4;

    ApplicationResult fail(ApplicationResult result);
    ApplicationResult startStrip();
    ApplicationResult startControls();
    MidiControllerConfig makeControllerConfig();

    TM1637Display displayDriver_;
    Tm1637StatusDisplay display_;
    NeoPixelStrip<controller_config::kNeoPixelDataPin,
                  controller_config::kStripLength * controller_config::kStripCount>
        strip_;
    MidiUsb midi_;
    MidiMap midiMap_;
    PatternMap patternMap_;
    ValueParameter valueParameters_[controller_config::kValueParameterCount];
    ControlButton footSwitches_[controller_config::kFootSwitchCount];
    ControlButton encoderSwitch_;
    ControlButton presetUp_;
    ControlButton presetDown_;
    ControlEncoder encoder_;
    Control* controls_[kControlCount];
    MidiController controller_;

    bool started_;
    uint32_t lastUpdateMilliseconds_;
    ConfigError configError_;
};

/** @brief The single Application instance, constructed on first use (after core start-up). */
Application& application();
