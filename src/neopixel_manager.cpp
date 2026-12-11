/**
 * @file neopixel_manager.cpp
 * @brief NeoPixelManager and NeoPixelPattern rendering. Pattern construction is in the header.
 */
#include "neopixel_manager.h"

#include <math.h>

namespace
{
    constexpr float kMinimumSpread = 0.05f;
    constexpr float kMinimumAutomaticSpread = 0.6f;
    constexpr float kAutomaticSpreadDivisor = 6.0f;
    constexpr uint8_t kFullAmount = UINT8_MAX;
    constexpr int32_t kSineOffset = 32768;
    constexpr uint8_t kSineShift = 8;
} // namespace

// ---------------------------------------------------------------------------
// NeoPixelPattern
// ---------------------------------------------------------------------------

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

bool NeoPixelManager::getPixel(size_t index, CRGB &colour) const
{
    if (index >= pixelCount_)
    {
        return false;
    }
    colour = pixels_[index];
    return true;
}

bool NeoPixelManager::setPixel(size_t index, const CRGB &colour)
{
    if (index >= pixelCount_)
    {
        return false;
    }
    pixels_[index] = colour;
    return true;
}

void NeoPixelManager::write()
{
    FastLED.show();
}

bool NeoPixelManager::addSubset(SubsetId &subsetId, size_t length)
{
    if (subsetCount_ >= kMaximumSubsets)
    {
        return false;
    }
    const size_t available = remainingPixels();
    const size_t claimed = (length == kRemainingPixels) ? available : length;
    if (claimed > available)
    {
        return false;
    }
    subsets_[subsetCount_].start = cursor_;
    subsets_[subsetCount_].length = claimed;
    cursor_ += claimed;
    subsetId = static_cast<SubsetId>(subsetCount_);
    ++subsetCount_;
    return true;
}

size_t NeoPixelManager::remainingPixels() const
{
    return pixelCount_ - cursor_;
}

bool NeoPixelManager::subsetLength(SubsetId subsetId, size_t &length) const
{
    SubsetRange range;
    if (!resolveRange(subsetId, range))
    {
        return false;
    }
    length = range.length;
    return true;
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

bool NeoPixelManager::setPattern(const NeoPixelPattern &pattern, SubsetId subsetId)
{
    SubsetRange range;
    if (!pattern.isValid() || !resolveRange(subsetId, range))
    {
        return false;
    }
    PatternSlot &slot = slots_[slotIndex(subsetId)];
    slot.pattern = pattern;
    slot.startMilliseconds = millis();
    slot.active = true;
    render(subsetId, slot, 0);
    return true;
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

bool NeoPixelManager::resolveRange(SubsetId subsetId, SubsetRange &range) const
{
    if (subsetId == kUnclaimed)
    {
        range.start = cursor_;
        range.length = remainingPixels();
        return true;
    }
    if (subsetId >= subsetCount_)
    {
        return false;
    }
    range = subsets_[subsetId];
    return true;
}

// Unclaimed pixels are re-resolved on every render because addSubset() shrinks them.
void NeoPixelManager::render(SubsetId subsetId, const PatternSlot &slot,
                             uint32_t elapsedMilliseconds)
{
    SubsetRange range;
    if (!resolveRange(subsetId, range))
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
