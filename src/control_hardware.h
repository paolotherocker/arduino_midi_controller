/**
 * @file control_hardware.h
 * @brief Physical controls (button, rotary encoder) that report a ControlAction.
 */
#pragma once

#include <Arduino.h>

#include "button.h"
#include "ky040.h"

/** @brief Action reported by a control. */
enum class ControlAction : uint8_t
{
    None,
    Snap1And2,
    Snap3And4,
    Snap5And6,
    Snap7And8,
    PresetUp,
    PresetDown,
    LooperRecordOverdub,
    LooperStopPlay,
    LooperUndo,
    LooperClear,
    ValueUp,
    ValueDown,
    ValueToggle,
    ValueDisplay,
    Stomp1,
    Stomp2,
    Stomp3,
    Stomp4
};

/** @brief Display mode for a NeoPixel group. */
enum class LedMode : uint8_t
{
    None,
    Snap1And2,
    Snap3And4,
    Snap5And6,
    Snap7And8,
    Looper,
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
 * Call begin() once from setup(), then update() every loop() iteration.
 * Instances are not interrupt-safe.
 */
class Control
{
public:
    /** @brief Validate settings and configure pins. Call once from setup(). */
    virtual ControlResult begin() = 0;

    /**
     * @brief Poll the hardware.
     * @return The action for the latest event, or ControlAction::None.
     */
    virtual ControlAction update() = 0;

protected:
    Control() = default;
    ~Control() = default;
};

/** @brief Reports an action on press, short release or long press of a button. */
class ControlButton : public Control
{
public:
    /**
     * @param pin Arduino pin number. Wired to ground, internal pull-up used.
     * @param actionPressed Reported on press.
     * @param actionShort Reported on release before the long press threshold.
     * @param actionLong Reported when the long press threshold is reached.
     * @param debounceMilliseconds Debounce time, must be > 0.
     * @param longPressMilliseconds Long press threshold, must be > 0.
     */
    explicit ControlButton(uint8_t pin,
                           ControlAction actionPressed = ControlAction::None,
                           ControlAction actionShort = ControlAction::None,
                           ControlAction actionLong = ControlAction::None,
                           uint32_t debounceMilliseconds = 10,
                           uint32_t longPressMilliseconds = 600);

    ControlResult begin() override;
    ControlAction update() override;

    /** @brief Replace the reported actions. */
    void setActions(ControlAction actionPressed, ControlAction actionShort,
                    ControlAction actionLong);

private:
    Button button_;
    ControlAction actionPressed_;
    ControlAction actionShort_;
    ControlAction actionLong_;
};

/** @brief Reports an action for clockwise or counter-clockwise rotation. */
class ControlEncoder : public Control
{
public:
    /**
     * @param dataPin Encoder DT pin.
     * @param clockPin Encoder CLK pin, must differ from dataPin.
     * @param actionClockwise Reported on clockwise rotation.
     * @param actionCounterClockwise Reported on counter-clockwise rotation.
     * @param debounceMilliseconds Minimum time between accepted transitions.
     */
    ControlEncoder(uint8_t dataPin, uint8_t clockPin,
                   ControlAction actionClockwise = ControlAction::ValueUp,
                   ControlAction actionCounterClockwise = ControlAction::ValueDown,
                   uint32_t debounceMilliseconds = 2);

    ControlResult begin() override;
    ControlAction update() override;

    /** @brief Replace the reported actions. */
    void setActions(ControlAction actionClockwise, ControlAction actionCounterClockwise);

private:
    KY040 encoder_;
    ControlAction actionClockwise_;
    ControlAction actionCounterClockwise_;
};
