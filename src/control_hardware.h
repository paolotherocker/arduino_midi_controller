/**
 * @file control_hardware.h
 * @brief Maps physical controls (buttons, rotary encoder) to ControlAction values.
 */
#pragma once

#include <Arduino.h>

#include "button.h"
#include "ky040.h"

/** @brief Action reported by a Control. */
enum class ControlAction : uint8_t
{
    None,
    Snap1And2,
    Snap3And4,
    Snap5And6,
    Snap7And8,
    PresetUp,
    PresetDown,
    ValueUp,
    ValueDown,
    ValueToggle,
    ValueDisplay,
    Stomp1,
    Stomp2,
    Stomp3,
    Stomp4
};

/** @brief Display mode for a NeoPixel subset. */
enum class LedMode : uint8_t
{
    None,
    Snap1And2,
    Snap3And4,
    Snap5And6,
    Snap7And8,
    Stomp1,
    Stomp2,
    Stomp3,
    Stomp4
};

/** @brief Result of Control::begin(). */
enum class ControlResult : uint8_t
{
    Ok,
    InvalidArgument ///< The underlying input rejected its configuration.
};

/**
 * @brief Base class for control hardware. Non-blocking, heap-free.
 *
 * Call begin() once from setup(). The application must call update() itself,
 * as often as possible, to sample the hardware. consume() only reports what
 * update() has already captured and never samples the pins, so update() may
 * run faster than consume().
 */
class Control
{
public:
    virtual ~Control() = default;

    /** @brief Validate settings and configure the pins. Call once from setup(). */
    virtual ControlResult begin() = 0;

    /**
     * @brief Sample the hardware and advance its state. Must be called by the application.
     * @note Call at least once per loop() iteration, and fast enough not to miss
     *       transitions. Does nothing before a successful begin().
     */
    virtual void update() = 0;

    /**
     * @brief Return and clear the latest action captured by update().
     * @return The action, or ControlAction::None if there is no new event.
     * @note Does not sample the hardware: without update() calls it never reports
     *       an action. Only the most recent event is kept.
     */
    virtual ControlAction consume() = 0;
};

/** @brief Reports an action for a button press, short release or long press. */
class ControlButton : public Control
{
public:
    /**
     * @param pin Arduino pin number. Wired to ground, internal pull-up.
     * @param initialActionPressed Reported on press.
     * @param initialActionShort Reported on release before the long press threshold.
     * @param initialActionLong Reported when the long press threshold is reached.
     * @param debounceMilliseconds Debounce time in ms, must be > 0.
     * @param longPressMilliseconds Long press threshold in ms, must be > 0.
     */
    explicit ControlButton(uint8_t pin,
                           ControlAction initialActionPressed = ControlAction::None,
                           ControlAction initialActionShort = ControlAction::None,
                           ControlAction initialActionLong = ControlAction::None,
                           uint32_t debounceMilliseconds = 10,
                           uint32_t longPressMilliseconds = 600);

    ControlResult begin() override;
    void update() override;
    ControlAction consume() override;

    ControlAction actionPressed; ///< Reported on press. May be changed at run time.
    ControlAction actionShort;   ///< Reported on short release. May be changed at run time.
    ControlAction actionLong;    ///< Reported on long press. May be changed at run time.

private:
    Button button_;
};

/** @brief Reports an action for clockwise or counter-clockwise rotation. */
class ControlEncoder : public Control
{
public:
    /**
     * @param dataPin Encoder DT pin.
     * @param clockPin Encoder CLK pin. Must differ from dataPin.
     * @param initialActionClockwise Reported on clockwise rotation.
     * @param initialActionCounterClockwise Reported on counter-clockwise rotation.
     * @param debounceMilliseconds Minimum time between transitions in ms. 0 disables.
     */
    ControlEncoder(uint8_t dataPin, uint8_t clockPin,
                   ControlAction initialActionClockwise = ControlAction::ValueUp,
                   ControlAction initialActionCounterClockwise = ControlAction::ValueDown,
                   uint32_t debounceMilliseconds = 2);

    /** @note The encoder must be at rest during begin(). */
    ControlResult begin() override;
    void update() override;
    ControlAction consume() override;

    ControlAction actionClockwise;        ///< Reported on clockwise rotation. May be changed at run time.
    ControlAction actionCounterClockwise; ///< Reported on counter-clockwise rotation. May be changed at run time.

private:
    KY040 encoder_;
};
