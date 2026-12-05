/**
 * @file button.h
 * @brief Debounced push-button with press, short release, long press and long release events.
 */
#pragma once

#include <Arduino.h>

/** @brief Events reported by Button::consume(). */
enum class ButtonEvent : uint8_t
{
    None,         ///< No new event.
    Press,        ///< Button was pressed.
    ShortRelease, ///< Released before the long press threshold.
    LongPress,    ///< Held for the long press duration.
    LongRelease   ///< Released after a LongPress.
};

/** @brief Result of Button::begin(). */
enum class ButtonResult : uint8_t
{
    Ok,
    InvalidArgument ///< Unsupported input mode, or a duration is zero.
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
     *        (external pull-up required). Other values are rejected by begin().
     * @param debounceMilliseconds Stable time before a level change is accepted. Must be > 0.
     * @param longPressMilliseconds Hold time for a long press. Must be > 0.
     */
    explicit Button(uint8_t pin, uint8_t inputMode = INPUT_PULLUP,
                    uint32_t debounceMilliseconds = 30,
                    uint32_t longPressMilliseconds = 600);

    /** @brief Validate settings and configure the pin. Call once from setup(). */
    ButtonResult begin();

    /** @brief Sample the pin and advance the state machine. Does nothing before a successful begin(). */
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
