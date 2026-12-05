/**
 * @file button.cpp
 * @brief Button implementation.
 */
#include "button.h"

Button::Button(uint8_t pin, uint8_t inputMode, uint32_t debounceMilliseconds,
               uint32_t longPressMilliseconds)
    : pin_(pin),
      inputMode_(inputMode),
      debounceMilliseconds_(debounceMilliseconds),
      longPressMilliseconds_(longPressMilliseconds),
      initialised_(false),
      lastLevelHigh_(true),
      lastEdgeMilliseconds_(0),
      pressStartMilliseconds_(0),
      state_(State::Idle),
      pendingEvent_(ButtonEvent::None) {}

ButtonResult Button::begin()
{
    if (inputMode_ != INPUT_PULLUP && inputMode_ != INPUT)
    {
        return ButtonResult::InvalidArgument;
    }
    if (debounceMilliseconds_ == 0 || longPressMilliseconds_ == 0)
    {
        return ButtonResult::InvalidArgument;
    }
    pinMode(pin_, inputMode_);
    lastLevelHigh_ = (digitalRead(pin_) == HIGH);
    lastEdgeMilliseconds_ = millis();
    state_ = State::Idle;
    pendingEvent_ = ButtonEvent::None;
    initialised_ = true;
    return ButtonResult::Ok;
}

void Button::update()
{
    if (!initialised_)
    {
        return;
    }
    const uint32_t now = millis();
    const bool levelHigh = (digitalRead(pin_) == HIGH);
    if (levelHigh != lastLevelHigh_)
    {
        lastLevelHigh_ = levelHigh;
        lastEdgeMilliseconds_ = now;
    }
    if (static_cast<uint32_t>(now - lastEdgeMilliseconds_) < debounceMilliseconds_)
    {
        return;
    }

    const bool pressed = !lastLevelHigh_;
    if (pressed && state_ == State::Idle)
    {
        state_ = State::Pressed;
        pressStartMilliseconds_ = now;
        pendingEvent_ = ButtonEvent::Press;
    }
    else if (!pressed && state_ != State::Idle)
    {
        pendingEvent_ = (state_ == State::Held) ? ButtonEvent::LongRelease
                                                : ButtonEvent::ShortRelease;
        state_ = State::Idle;
    }
    else if (pressed && state_ == State::Pressed &&
             static_cast<uint32_t>(now - pressStartMilliseconds_) >= longPressMilliseconds_)
    {
        state_ = State::Held;
        pendingEvent_ = ButtonEvent::LongPress;
    }
}

ButtonEvent Button::consume()
{
    const ButtonEvent event = pendingEvent_;
    pendingEvent_ = ButtonEvent::None;
    return event;
}

bool Button::isPressed() const
{
    return state_ != State::Idle;
}
