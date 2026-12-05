/**
 * @file neopixel_manager.cpp
 * @brief NeoPixelManager and NeoPixelPattern implementation.
 */
#include "neopixel_manager.h"

#include <math.h>

namespace
{
    constexpr float kMinimumSpread = 0.05f;
    constexpr float kMinimumAutomaticSpread = 0.6f;
    constexpr float kAutomaticSpreadDivisor = 6.0f;
    constexpr float kDegreesPerTurn = 360.0f;
    constexpr float kAngleStepsPerTurn = 65536.0f;
    constexpr uint8_t kFullAmount = UINT8_MAX;
    constexpr int32_t kSineOffset = 32768;
    constexpr uint8_t kSineShift = 8;

    float fractionOfTurn(float degrees)
    {
        float fraction = fmodf(degrees, kDegreesPerTurn) / kDegreesPerTurn;
        if (fraction < 0.0f)
        {
            fraction += 1.0f;
        }
        return fraction;
    }

} // namespace

// ---------------------------------------------------------------------------
// NeoPixelPattern
// ---------------------------------------------------------------------------

NeoPixelPattern NeoPixelPattern::solid(const CRGB &colour)
{
    NeoPixelPattern pattern;
    pattern.kind_ = Kind::Solid;
    pattern.colourOne_ = colour;
    return pattern;
}

NeoPixelPattern NeoPixelPattern::off()
{
    NeoPixelPattern pattern;
    pattern.kind_ = Kind::Off;
    return pattern;
}

NeoPixelPattern NeoPixelPattern::pulse(const CRGB &troughColour, const CRGB &peakColour,
                                       uint32_t periodMilliseconds, float phaseDegrees)
{
    NeoPixelPattern pattern;
    if (periodMilliseconds == 0)
    {
        return pattern;
    }
    pattern.kind_ = Kind::Pulse;
    pattern.colourOne_ = troughColour;
    pattern.colourTwo_ = peakColour;
    pattern.periodMilliseconds_ = periodMilliseconds;
    pattern.phaseAngle_ = static_cast<uint16_t>(
        static_cast<uint32_t>(fractionOfTurn(phaseDegrees) * kAngleStepsPerTurn));
    return pattern;
}

NeoPixelPattern NeoPixelPattern::flash(const CRGB &onColour, const CRGB &offColour,
                                       uint32_t periodMilliseconds, float duty,
                                       uint32_t repeats, float phaseDegrees)
{
    NeoPixelPattern pattern;
    if (periodMilliseconds == 0 || duty < 0.0f || duty > 1.0f)
    {
        return pattern;
    }
    pattern.kind_ = Kind::Flash;
    pattern.colourOne_ = onColour;
    pattern.colourTwo_ = offColour;
    pattern.periodMilliseconds_ = periodMilliseconds;
    pattern.duty_ = duty;
    pattern.repeats_ = repeats;
    pattern.phaseMilliseconds_ = static_cast<uint32_t>(
        fractionOfTurn(phaseDegrees) * static_cast<float>(periodMilliseconds));
    return pattern;
}

NeoPixelPattern NeoPixelPattern::wave(const CRGB &tailColour, const CRGB &peakColour,
                                      uint32_t periodMilliseconds, float phaseDegrees,
                                      float spread)
{
    NeoPixelPattern pattern;
    if (periodMilliseconds == 0)
    {
        return pattern;
    }
    pattern.kind_ = Kind::Wave;
    pattern.colourOne_ = tailColour;
    pattern.colourTwo_ = peakColour;
    pattern.periodMilliseconds_ = periodMilliseconds;
    pattern.spread_ = spread;
    pattern.phaseMilliseconds_ = static_cast<uint32_t>(
        fractionOfTurn(phaseDegrees) * static_cast<float>(periodMilliseconds));
    return pattern;
}

bool NeoPixelPattern::isValid() const
{
    return kind_ != Kind::Invalid;
}

bool NeoPixelPattern::isAnimated() const
{
    return kind_ == Kind::Pulse || kind_ == Kind::Flash || kind_ == Kind::Wave;
}

CRGB NeoPixelPattern::colourAt(size_t pixelIndex, size_t pixelCount,
                               uint32_t elapsedMilliseconds) const
{
    switch (kind_)
    {
    case Kind::Solid:
        return colourOne_;
    case Kind::Pulse:
        return pulseColour(elapsedMilliseconds);
    case Kind::Flash:
        return flashColour(elapsedMilliseconds);
    case Kind::Wave:
        return waveColour(pixelIndex, pixelCount, elapsedMilliseconds);
    case Kind::Off:
    case Kind::Invalid:
    default:
        return CRGB(CRGB::Black);
    }
}

CRGB NeoPixelPattern::pulseColour(uint32_t elapsedMilliseconds) const
{
    const uint32_t intoCycle = elapsedMilliseconds % periodMilliseconds_;
    const uint16_t angle = static_cast<uint16_t>(
        (static_cast<uint64_t>(intoCycle) << 16) / periodMilliseconds_ + phaseAngle_);
    const int32_t sine = sin16(angle);
    const uint8_t amount = static_cast<uint8_t>((sine + kSineOffset) >> kSineShift);
    return colourOne_.lerp8(colourTwo_, amount);
}

CRGB NeoPixelPattern::flashColour(uint32_t elapsedMilliseconds) const
{
    if (repeats_ != kRepeatForever)
    {
        const uint64_t totalMilliseconds = static_cast<uint64_t>(repeats_) * periodMilliseconds_;
        if (elapsedMilliseconds >= totalMilliseconds)
        {
            return colourTwo_;
        }
    }
    const uint32_t intoCycle =
        static_cast<uint32_t>((static_cast<uint64_t>(elapsedMilliseconds) + phaseMilliseconds_) %
                              periodMilliseconds_);
    const float onTime = duty_ * static_cast<float>(periodMilliseconds_);
    return (static_cast<float>(intoCycle) < onTime) ? colourOne_ : colourTwo_;
}

CRGB NeoPixelPattern::waveColour(size_t pixelIndex, size_t pixelCount,
                                 uint32_t elapsedMilliseconds) const
{
    if (pixelCount == 0)
    {
        return colourOne_;
    }
    const uint32_t intoCycle =
        static_cast<uint32_t>((static_cast<uint64_t>(elapsedMilliseconds) + phaseMilliseconds_) %
                              periodMilliseconds_);
    const float count = static_cast<float>(pixelCount);
    const float peak = (static_cast<float>(intoCycle) / static_cast<float>(periodMilliseconds_)) * count;

    const float rawDistance = fabsf(static_cast<float>(pixelIndex) - peak);
    float distance = fminf(rawDistance, count - rawDistance);

    // Hold the nearest pixel at full brightness for its whole turn to avoid flicker.
    const size_t nearestIndex = static_cast<size_t>(peak + 0.5f) % pixelCount;
    if (pixelIndex == nearestIndex)
    {
        distance = 0.0f;
    }

    const float sigma = (spread_ >= 0.0f)
                            ? fmaxf(spread_, kMinimumSpread)
                            : fmaxf(kMinimumAutomaticSpread, count / kAutomaticSpreadDivisor);
    const float weight = expf(-(distance * distance) / (2.0f * sigma * sigma));
    const uint8_t amount = static_cast<uint8_t>(weight * kFullAmount + 0.5f);
    return colourOne_.lerp8(colourTwo_, amount);
}

// ---------------------------------------------------------------------------
// NeoPixelManager
// ---------------------------------------------------------------------------

NeoPixelManager::NeoPixelManager(CRGB *pixels, size_t pixelCount)
    : pixels_(pixels), pixelCount_(pixelCount) {}

size_t NeoPixelManager::size() const
{
    return pixelCount_;
}

NeoPixelResult NeoPixelManager::getPixel(size_t index, CRGB &colour) const
{
    if (index >= pixelCount_)
    {
        return NeoPixelResult::OutOfRange;
    }
    colour = pixels_[index];
    return NeoPixelResult::Ok;
}

NeoPixelResult NeoPixelManager::setPixel(size_t index, const CRGB &colour)
{
    if (index >= pixelCount_)
    {
        return NeoPixelResult::OutOfRange;
    }
    pixels_[index] = colour;
    return NeoPixelResult::Ok;
}

void NeoPixelManager::write()
{
    FastLED.show();
}

NeoPixelResult NeoPixelManager::addSubset(SubsetId &subsetId, size_t length)
{
    if (subsetCount_ >= kMaximumSubsets)
    {
        return NeoPixelResult::SubsetTableFull;
    }
    const size_t available = remainingPixels();
    const size_t claimed = (length == kRemainingPixels) ? available : length;
    if (claimed > available)
    {
        return NeoPixelResult::OutOfRange;
    }
    subsets_[subsetCount_].start = cursor_;
    subsets_[subsetCount_].length = claimed;
    cursor_ += claimed;
    subsetId = static_cast<SubsetId>(subsetCount_);
    ++subsetCount_;
    return NeoPixelResult::Ok;
}

size_t NeoPixelManager::remainingPixels() const
{
    return pixelCount_ - cursor_;
}

NeoPixelResult NeoPixelManager::subsetLength(SubsetId subsetId, size_t &length) const
{
    SubsetRange range;
    const NeoPixelResult result = resolveRange(subsetId, range);
    if (result == NeoPixelResult::Ok)
    {
        length = range.length;
    }
    return result;
}

void NeoPixelManager::clear()
{
    clearPatterns();
    fill_solid(pixels_, static_cast<uint16_t>(pixelCount_), CRGB(CRGB::Black));
}

void NeoPixelManager::reset()
{
    clear();
    subsetCount_ = 0;
    cursor_ = 0;
}

NeoPixelResult NeoPixelManager::setPattern(const NeoPixelPattern &pattern, SubsetId subsetId)
{
    if (!pattern.isValid())
    {
        return NeoPixelResult::InvalidPattern;
    }
    SubsetRange range;
    const NeoPixelResult result = resolveRange(subsetId, range);
    if (result != NeoPixelResult::Ok)
    {
        return result;
    }
    PatternSlot &slot = slots_[slotIndex(subsetId)];
    slot.pattern = pattern;
    slot.startMilliseconds = millis();
    slot.active = true;
    render(subsetId, slot, 0);
    return NeoPixelResult::Ok;
}

void NeoPixelManager::clearPatterns()
{
    for (PatternSlot &slot : slots_)
    {
        slot.active = false;
    }
}

void NeoPixelManager::update()
{
    const uint32_t now = millis();
    for (size_t index = 0; index <= kMaximumSubsets; ++index)
    {
        const PatternSlot &slot = slots_[index];
        if (!slot.active || !slot.pattern.isAnimated())
        {
            continue;
        }
        const SubsetId subsetId = (index == kMaximumSubsets) ? kUnclaimed : static_cast<SubsetId>(index);
        render(subsetId, slot, now - slot.startMilliseconds);
    }
}

size_t NeoPixelManager::slotIndex(SubsetId subsetId)
{
    return (subsetId == kUnclaimed) ? kMaximumSubsets : subsetId;
}

NeoPixelResult NeoPixelManager::resolveRange(SubsetId subsetId, SubsetRange &range) const
{
    if (subsetId == kUnclaimed)
    {
        range.start = cursor_;
        range.length = remainingPixels();
        return NeoPixelResult::Ok;
    }
    if (subsetId >= subsetCount_)
    {
        return NeoPixelResult::UnknownSubset;
    }
    range = subsets_[subsetId];
    return NeoPixelResult::Ok;
}

// Unclaimed pixels are re-resolved on every render because addSubset() shrinks them.
void NeoPixelManager::render(SubsetId subsetId, const PatternSlot &slot,
                             uint32_t elapsedMilliseconds)
{
    SubsetRange range;
    if (resolveRange(subsetId, range) != NeoPixelResult::Ok)
    {
        return;
    }
    if (!slot.pattern.isAnimated())
    {
        fill_solid(&pixels_[range.start], static_cast<uint16_t>(range.length),
                   slot.pattern.colourAt(0, range.length, 0));
        return;
    }
    for (size_t offset = 0; offset < range.length; ++offset)
    {
        pixels_[range.start + offset] =
            slot.pattern.colourAt(offset, range.length, elapsedMilliseconds);
    }
}
