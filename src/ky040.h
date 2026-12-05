/**
 * @file ky040.h
 * @brief Polled quadrature decoder for the KY-040 rotary encoder (rotation only, no switch).
 */
#pragma once

#include <Arduino.h>

/** @brief Rotation reported by KY040::consume(). */
enum class RotaryEvent : uint8_t
{
    None,            ///< No net rotation since the last consume().
    Clockwise,       ///< Net clockwise rotation.
    CounterClockwise ///< Net counter-clockwise rotation.
};

/** @brief Result of KY040::begin(). */
enum class RotaryResult : uint8_t
{
    Ok,
    InvalidArgument ///< Both pins are the same, or the input mode is unsupported.
};

/**
 * @brief Polled KY-040 reader. Non-blocking.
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
     *        (external pull-up required). Other values are rejected by begin().
     * @param debounceMilliseconds Minimum time between accepted transitions. 0 disables.
     */
    KY040(uint8_t dataPin, uint8_t clockPin, uint8_t inputMode = INPUT_PULLUP,
          uint32_t debounceMilliseconds = 2);

    /** @brief Validate settings, configure pins and capture the rest state. Call once from setup(). */
    RotaryResult begin();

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
