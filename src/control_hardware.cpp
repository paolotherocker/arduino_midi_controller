/**
 * @file control_hardware.cpp
 * @brief Implementation of Button, KY040, ControlButton and ControlEncoder.
 */
#include "control_hardware.h"

namespace
{
    constexpr uint8_t kStatusBitsPerState = 2;
    constexpr uint8_t kClockBit = 0b01;
    constexpr uint8_t kDataBit = 0b10;
} // namespace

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

ControlResult Button::begin()
{
    if (inputMode_ != INPUT_PULLUP && inputMode_ != INPUT)
    {
        return ControlResult::InvalidArgument;
    }
    if (debounceMilliseconds_ == 0 || longPressMilliseconds_ == 0)
    {
        return ControlResult::InvalidArgument;
    }
    pinMode(pin_, inputMode_);
    lastLevelHigh_ = (digitalRead(pin_) == HIGH);
    lastEdgeMilliseconds_ = millis();
    state_ = State::Idle;
    pendingEvent_ = ButtonEvent::None;
    initialised_ = true;
    return ControlResult::Ok;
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

KY040::KY040(uint8_t dataPin, uint8_t clockPin, uint8_t inputMode,
             uint32_t debounceMilliseconds)
    : dataPin_(dataPin),
      clockPin_(clockPin),
      inputMode_(inputMode),
      debounceMilliseconds_(debounceMilliseconds),
      initialised_(false),
      lastStatus_(0),
      clockwiseTransition_(0),
      counterClockwiseTransition_(0),
      lastChangeMilliseconds_(0),
      positionDelta_(0) {}

uint8_t KY040::readStatus() const
{
    const uint8_t data = (digitalRead(dataPin_) == HIGH) ? 1 : 0;
    const uint8_t clock = (digitalRead(clockPin_) == HIGH) ? 1 : 0;
    return static_cast<uint8_t>((data << 1) | clock);
}

ControlResult KY040::begin()
{
    if (dataPin_ == clockPin_)
    {
        return ControlResult::InvalidArgument;
    }
    if (inputMode_ != INPUT_PULLUP && inputMode_ != INPUT)
    {
        return ControlResult::InvalidArgument;
    }
    pinMode(dataPin_, inputMode_);
    pinMode(clockPin_, inputMode_);

    lastStatus_ = readStatus();
    lastChangeMilliseconds_ = millis();
    positionDelta_ = 0;

    // Clockwise: CLK flips first out of rest. Counter-clockwise: DT flips first.
    const uint8_t rest = lastStatus_;
    clockwiseTransition_ =
        static_cast<uint8_t>((rest << kStatusBitsPerState) | (rest ^ kClockBit));
    counterClockwiseTransition_ =
        static_cast<uint8_t>((rest << kStatusBitsPerState) | (rest ^ kDataBit));
    initialised_ = true;
    return ControlResult::Ok;
}

void KY040::update()
{
    if (!initialised_)
    {
        return;
    }
    const uint8_t newStatus = readStatus();
    if (newStatus == lastStatus_)
    {
        return;
    }

    const uint32_t now = millis();
    const bool inDebounce =
        static_cast<uint32_t>(now - lastChangeMilliseconds_) < debounceMilliseconds_;

    // Track state on every edge, even debounced ones, so the next accepted
    // edge is classified against the true prior state.
    const uint8_t transition =
        static_cast<uint8_t>((lastStatus_ << kStatusBitsPerState) | newStatus);
    lastStatus_ = newStatus;
    if (inDebounce)
    {
        return;
    }

    if (transition == clockwiseTransition_)
    {
        if (positionDelta_ < INT16_MAX)
        {
            ++positionDelta_;
        }
    }
    else if (transition == counterClockwiseTransition_)
    {
        if (positionDelta_ > INT16_MIN)
        {
            --positionDelta_;
        }
    }
    lastChangeMilliseconds_ = now;
}

RotaryEvent KY040::consume()
{
    const int16_t delta = positionDelta_;
    positionDelta_ = 0;
    if (delta > 0)
    {
        return RotaryEvent::Clockwise;
    }
    if (delta < 0)
    {
        return RotaryEvent::CounterClockwise;
    }
    return RotaryEvent::None;
}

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
    return button_.begin();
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

bool ControlButton::reportsAction(ControlAction action) const
{
    return action != ControlAction::None &&
           (action == actionPressed_ || action == actionShort_ || action == actionLong_);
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
    return encoder_.begin();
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

bool ControlEncoder::reportsAction(ControlAction action) const
{
    return action != ControlAction::None &&
           (action == actionClockwise_ || action == actionCounterClockwise_);
}

void ControlEncoder::setActions(ControlAction actionClockwise,
                                ControlAction actionCounterClockwise)
{
    actionClockwise_ = actionClockwise;
    actionCounterClockwise_ = actionCounterClockwise;
}
