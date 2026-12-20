/**
 * @file control_hardware.h
 * @brief Physical controls (button, rotary encoder) that report a ControlAction.
 *
 * Contains the low-level Button and KY040 input drivers and the Control
 * classes that map their events to actions. Settings are not validated at
 * runtime: the board pins are checked by static_assert in config.h.
 */
#pragma once

#include <Arduino.h>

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
    Stomp4,
    BluetoothPairing ///< Opens the Bluetooth pairing window.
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

/** @brief Events reported by Button::consume(). */
enum class ButtonEvent : uint8_t
{
    None,         ///< No new event.
    Press,        ///< Button was pressed.
    ShortRelease, ///< Released before the long press threshold.
    LongPress,    ///< Held for the long press duration.
    LongRelease   ///< Released after a LongPress.
};

/**
 * @brief Polled, debounced, active-low button. Non-blocking.
 *
 * Wire the button between the pin and ground. Call update() every loop()
 * iteration, then consume(). Only the most recent event is kept; earlier
 * unconsumed events are discarded.
 */
class Button
{
public:
    /**
     * @param pin Arduino pin number.
     * @param inputMode INPUT_PULLUP (default, internal pull-up) or INPUT
     *        (external pull-up required). Passed straight to pinMode().
     * @param debounceMilliseconds Stable time before a level change is accepted. Must be > 0.
     * @param longPressMilliseconds Hold time for a long press. Must be > 0.
     */
    explicit Button(uint8_t pin, uint8_t inputMode = INPUT_PULLUP,
                    uint32_t debounceMilliseconds = 30,
                    uint32_t longPressMilliseconds = 600);

    /**
     * @brief Configure the pin. Call once from setup().
     * @return true on success, false on failure.
     */
    bool begin();

    /** @brief Sample the pin and advance the state machine. Does nothing before begin(). */
    void update();

    /** @brief Return and clear the latest event. */
    ButtonEvent consume();

    /** @brief True while the button is held (debounced). */
    bool isPressed() const;

private:
    enum class State : uint8_t
    {
        Idle,
        Pressed,
        Held
    };

    uint8_t pin_;
    uint8_t inputMode_;
    uint32_t debounceMilliseconds_;
    uint32_t longPressMilliseconds_;
    bool initialised_;
    bool lastLevelHigh_;
    uint32_t lastEdgeMilliseconds_;
    uint32_t pressStartMilliseconds_;
    State state_;
    ButtonEvent pendingEvent_;
};

/** @brief Rotation reported by KY040::consume(). */
enum class RotaryEvent : uint8_t
{
    None,            ///< No net rotation since the last consume().
    Clockwise,       ///< Net clockwise rotation.
    CounterClockwise ///< Net counter-clockwise rotation.
};

/**
 * @brief Polled KY-040 reader (rotation only, no switch). Non-blocking.
 *
 * Call update() every loop() iteration, and fast enough not to miss
 * transitions. consume() reports only the net direction since the last call.
 * The rest state read in begin() defines the valid step transitions, so the
 * encoder must be at rest during begin().
 */
class KY040
{
public:
    /**
     * @param dataPin DT pin.
     * @param clockPin CLK pin. Must differ from dataPin.
     * @param inputMode INPUT_PULLUP (default, internal pull-up) or INPUT
     *        (external pull-up required). Passed straight to pinMode().
     * @param debounceMilliseconds Minimum time between accepted transitions. 0 disables.
     */
    KY040(uint8_t dataPin, uint8_t clockPin, uint8_t inputMode = INPUT_PULLUP,
          uint32_t debounceMilliseconds = 2);

    /**
     * @brief Configure pins and capture the rest state. Call once from setup().
     * @return true on success, false on failure.
     */
    bool begin();

    /** @brief Sample both pins and accumulate rotation. */
    void update();

    /** @brief Return and clear the net rotation direction. */
    RotaryEvent consume();

private:
    uint8_t readStatus() const;

    uint8_t dataPin_;
    uint8_t clockPin_;
    uint8_t inputMode_;
    uint32_t debounceMilliseconds_;
    bool initialised_;
    uint8_t lastStatus_;
    uint8_t clockwiseTransition_;
    uint8_t counterClockwiseTransition_;
    uint32_t lastChangeMilliseconds_;
    int16_t positionDelta_;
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
    /**
     * @brief Configure pins. Call once from setup().
     * @return true on success, false on failure.
     */
    virtual bool begin() = 0;

    /**
     * @brief Poll the hardware.
     * @return The action for the latest event, or ControlAction::None.
     */
    virtual ControlAction update() = 0;

    /** @brief True if this control can report the action. Always false for ControlAction::None. */
    virtual bool reportsAction(ControlAction action) const = 0;

protected:
    Control() = default;
    ~Control() = default;
};

/**
 * @brief The three actions a button can report.
 *
 * Aggregate, so it can be defined inline as {pressed, short, long}.
 * Use ControlAction::None for an action the button does not report.
 */
struct ControlButtonActions
{
    ControlAction actionPressed; ///< Reported on press.
    ControlAction actionShort;   ///< Reported on release before the long press threshold.
    ControlAction actionLong;    ///< Reported when the long press threshold is reached.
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

    bool begin() override;
    ControlAction update() override;
    bool reportsAction(ControlAction action) const override;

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

    bool begin() override;
    ControlAction update() override;
    bool reportsAction(ControlAction action) const override;

    /** @brief Replace the reported actions. */
    void setActions(ControlAction actionClockwise, ControlAction actionCounterClockwise);

private:
    KY040 encoder_;
    ControlAction actionClockwise_;
    ControlAction actionCounterClockwise_;
};
