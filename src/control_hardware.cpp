/**
 * @file control_hardware.cpp
 * @brief Implementation of ControlButton and ControlEncoder.
 */
#include "control_hardware.h"

ControlButton::ControlButton(uint8_t pin, ControlAction initialActionPressed,
                             ControlAction initialActionShort, ControlAction initialActionLong,
                             uint32_t debounceMilliseconds, uint32_t longPressMilliseconds)
    : actionPressed(initialActionPressed),
      actionShort(initialActionShort),
      actionLong(initialActionLong),
      button_(pin, INPUT_PULLUP, debounceMilliseconds, longPressMilliseconds)
{
}

ControlResult ControlButton::begin()
{
    return button_.begin() == ButtonResult::Ok ? ControlResult::Ok : ControlResult::InvalidArgument;
}

void ControlButton::update()
{
    button_.update();
}

ControlAction ControlButton::consume()
{
    switch (button_.consume())
    {
    case ButtonEvent::Press:
        return actionPressed;
    case ButtonEvent::ShortRelease:
        return actionShort;
    case ButtonEvent::LongPress:
        return actionLong;
    default:
        return ControlAction::None;
    }
}

ControlEncoder::ControlEncoder(uint8_t dataPin, uint8_t clockPin,
                               ControlAction initialActionClockwise,
                               ControlAction initialActionCounterClockwise,
                               uint32_t debounceMilliseconds)
    : actionClockwise(initialActionClockwise),
      actionCounterClockwise(initialActionCounterClockwise),
      encoder_(dataPin, clockPin, INPUT_PULLUP, debounceMilliseconds)
{
}

ControlResult ControlEncoder::begin()
{
    return encoder_.begin() == RotaryResult::Ok ? ControlResult::Ok : ControlResult::InvalidArgument;
}

void ControlEncoder::update()
{
    encoder_.update();
}

ControlAction ControlEncoder::consume()
{
    switch (encoder_.consume())
    {
    case RotaryEvent::Clockwise:
        return actionClockwise;
    case RotaryEvent::CounterClockwise:
        return actionCounterClockwise;
    default:
        return ControlAction::None;
    }
}
