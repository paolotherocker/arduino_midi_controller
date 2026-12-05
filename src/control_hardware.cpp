/**
 * @file control_hardware.cpp
 * @brief Implementation of ControlButton and ControlEncoder.
 */
#include "control_hardware.h"

ControlButton::ControlButton(uint8_t pin, ControlAction actionPressed,
                             ControlAction actionShort, ControlAction actionLong,
                             uint32_t debounceMilliseconds, uint32_t longPressMilliseconds)
    : button_(pin, INPUT_PULLUP, debounceMilliseconds, longPressMilliseconds),
      actionPressed_(actionPressed),
      actionShort_(actionShort),
      actionLong_(actionLong)
{
}

ControlResult ControlButton::begin()
{
    return button_.begin() == ButtonResult::Ok ? ControlResult::Ok
                                               : ControlResult::InvalidArgument;
}

ControlAction ControlButton::update()
{
    button_.update();

    switch (button_.consume())
    {
    case ButtonEvent::Press:
        return actionPressed_;
    case ButtonEvent::ShortRelease:
        return actionShort_;
    case ButtonEvent::LongPress:
        return actionLong_;
    default:
        return ControlAction::None;
    }
}

void ControlButton::setActions(ControlAction actionPressed, ControlAction actionShort,
                               ControlAction actionLong)
{
    actionPressed_ = actionPressed;
    actionShort_ = actionShort;
    actionLong_ = actionLong;
}

ControlEncoder::ControlEncoder(uint8_t dataPin, uint8_t clockPin,
                               ControlAction actionClockwise,
                               ControlAction actionCounterClockwise,
                               uint32_t debounceMilliseconds)
    : encoder_(dataPin, clockPin, INPUT_PULLUP, debounceMilliseconds),
      actionClockwise_(actionClockwise),
      actionCounterClockwise_(actionCounterClockwise)
{
}

ControlResult ControlEncoder::begin()
{
    return encoder_.begin() == RotaryResult::Ok ? ControlResult::Ok
                                                : ControlResult::InvalidArgument;
}

ControlAction ControlEncoder::update()
{
    encoder_.update();

    switch (encoder_.consume())
    {
    case RotaryEvent::Clockwise:
        return actionClockwise_;
    case RotaryEvent::CounterClockwise:
        return actionCounterClockwise_;
    default:
        return ControlAction::None;
    }
}

void ControlEncoder::setActions(ControlAction actionClockwise,
                                ControlAction actionCounterClockwise)
{
    actionClockwise_ = actionClockwise;
    actionCounterClockwise_ = actionCounterClockwise;
}
