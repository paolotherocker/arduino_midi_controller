/**
 * @file display.cpp
 * @brief TM1637 implementation of the Display interface.
 */
#include "display.h"

#include <string.h>

namespace
{

    constexpr uint8_t kSegmentBlank = 0x00;
    constexpr uint8_t kSegmentDash = 0x40;
    constexpr uint8_t kSegmentLetterE = 0x79;
    constexpr uint8_t kMaximumPreset = 99;
    constexpr uint8_t kDecimalBase = 10;
    constexpr uint8_t kHundred = 100;
    constexpr uint8_t kLetterCount = 26;

    // Bit 0 is segment A, bit 6 is segment G.
    constexpr uint8_t kDigitSegments[kDecimalBase] = {
        0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

    // A to Z. Letters a seven-segment cannot draw are approximated.
    constexpr uint8_t kLetterSegments[kLetterCount] = {
        0x77, 0x7C, 0x39, 0x5E, 0x79, 0x71, 0x3D, 0x76, 0x30,
        0x1E, 0x76, 0x38, 0x37, 0x54, 0x3F, 0x73, 0x67, 0x50,
        0x6D, 0x78, 0x3E, 0x3E, 0x3E, 0x76, 0x6E, 0x5B};

    static_assert(Tm1637StatusDisplay::kDigitCount == 4,
                  "Layouts below assume four digits");

    uint8_t encodeDigit(uint8_t digit) { return kDigitSegments[digit % kDecimalBase]; }

    // Characters with no segment pattern encode as blank.
    uint8_t encodeLabel(char label)
    {
        if (label >= '0' && label <= '9')
        {
            return encodeDigit(static_cast<uint8_t>(label - '0'));
        }
        if (label >= 'A' && label <= 'Z')
        {
            return kLetterSegments[label - 'A'];
        }
        if (label >= 'a' && label <= 'z')
        {
            return kLetterSegments[label - 'a'];
        }
        if (label == '-')
        {
            return kSegmentDash;
        }
        return kSegmentBlank;
    }

} // namespace

Tm1637StatusDisplay::Tm1637StatusDisplay(TM1637Display &driver,
                                         uint32_t hangDurationMilliseconds,
                                         uint8_t brightness)
    : driver_(driver),
      hangDurationMilliseconds_(hangDurationMilliseconds),
      brightness_(brightness),
      valueReadout_{' ', 0},
      valueTouchedAtMilliseconds_(0),
      valueActive_(false),
      errorLatched_(false),
      shownValid_(false),
      shownSegments_{} {}

bool Tm1637StatusDisplay::begin()
{
    driver_.setBrightness(brightness_);
    const uint8_t blank[kDigitCount] = {
        kSegmentBlank, kSegmentBlank, kSegmentBlank, kSegmentBlank};
    writeIfChanged(blank);
    return false;
}

bool Tm1637StatusDisplay::refresh(uint8_t preset,
                                  uint8_t snap,
                                  const ValueReadout *touchedValue,
                                  uint32_t nowMilliseconds)
{
    if (errorLatched_)
    {
        return false;
    }
    if (touchedValue != nullptr)
    {
        valueReadout_ = *touchedValue;
        valueActive_ = true;
        valueTouchedAtMilliseconds_ = nowMilliseconds;
    }

    // Unsigned subtraction keeps the comparison correct across rollover.
    const bool valueCurrent =
        valueActive_ &&
        (nowMilliseconds - valueTouchedAtMilliseconds_) < hangDurationMilliseconds_;

    uint8_t segments[kDigitCount];
    if (valueCurrent)
    {
        const uint8_t value = valueReadout_.value;
        const uint8_t hundreds = value / kHundred;
        const uint8_t tens = (value / kDecimalBase) % kDecimalBase;
        segments[0] = encodeLabel(valueReadout_.label);
        segments[1] = hundreds > 0 ? encodeDigit(hundreds) : kSegmentBlank;
        segments[2] = (hundreds > 0 || tens > 0) ? encodeDigit(tens) : kSegmentBlank;
        segments[3] = encodeDigit(value);
    }
    else
    {
        valueActive_ = false;
        const uint8_t shownPreset = preset > kMaximumPreset ? kMaximumPreset : preset;
        const uint8_t presetTens = shownPreset / kDecimalBase;
        segments[0] = presetTens > 0 ? encodeDigit(presetTens) : kSegmentBlank;
        segments[1] = encodeDigit(shownPreset);
        segments[2] = kSegmentDash;
        segments[3] = encodeDigit(snap);
    }
    writeIfChanged(segments);
    return false;
}

bool Tm1637StatusDisplay::showError(uint8_t code)
{
    errorLatched_ = true;
    const uint8_t segments[kDigitCount] = {
        kSegmentLetterE,
        encodeDigit(code / kHundred),
        encodeDigit((code / kDecimalBase) % kDecimalBase),
        encodeDigit(code)};
    writeIfChanged(segments);
    return false;
}

void Tm1637StatusDisplay::writeIfChanged(const uint8_t (&segments)[kDigitCount])
{
    if (shownValid_ && memcmp(segments, shownSegments_, kDigitCount) == 0)
    {
        return;
    }
    driver_.setSegments(segments, kDigitCount, 0);
    memcpy(shownSegments_, segments, kDigitCount);
    shownValid_ = true;
}
