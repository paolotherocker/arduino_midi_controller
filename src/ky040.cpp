/**
 * @file ky040.cpp
 * @brief KY040 implementation.
 */
#include "ky040.h"

namespace
{
    constexpr uint8_t kStatusBitsPerState = 2;
    constexpr uint8_t kClockBit = 0b01;
    constexpr uint8_t kDataBit = 0b10;
} // namespace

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

RotaryResult KY040::begin()
{
    if (dataPin_ == clockPin_)
    {
        return RotaryResult::InvalidArgument;
    }
    if (inputMode_ != INPUT_PULLUP && inputMode_ != INPUT)
    {
        return RotaryResult::InvalidArgument;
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
    return RotaryResult::Ok;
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
