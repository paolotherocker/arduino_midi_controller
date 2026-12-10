/**
 * @file neopixel_manager.h
 * @brief Named pixel subsets and animated patterns on a FastLED WS2812 strip.
 */
#pragma once

#include <Arduino.h>
#include <FastLED.h>
#include <stddef.h>
#include <stdint.h>

/** @brief Status codes returned by the NeoPixelManager API. */
enum class NeoPixelResult : uint8_t
{
    Ok,
    InvalidArgument,
    OutOfRange,
    UnknownSubset,
    SubsetTableFull,
    InvalidPattern,
    AlreadyStarted
};

/**
 * @brief Immutable colour pattern, created with the static factories.
 *
 * Literal value type with no heap use. Construction, factories, isValid() and isAnimated()
 * are constexpr, so patterns can be built and checked at compile time. A pattern built from
 * invalid arguments reports isValid() == false and is rejected by NeoPixelManager::setPattern().
 */
class NeoPixelPattern
{
public:
    /** @brief Flash `repeats` value meaning "never stop". */
    static constexpr uint32_t kRepeatForever = UINT32_MAX;
    /** @brief Wave `spread` value meaning "derive from the subset length". */
    static constexpr float kAutomaticSpread = -1.0f;

    /** @brief Invalid pattern. Use a factory instead. */
    constexpr NeoPixelPattern() = default;

    /** @brief Static colour. */
    static constexpr NeoPixelPattern solid(const CRGB &colour)
    {
        NeoPixelPattern pattern;
        pattern.kind_ = Kind::Solid;
        pattern.colourOne_ = colour;
        return pattern;
    }

    /** @brief Blank (black). */
    static constexpr NeoPixelPattern off()
    {
        NeoPixelPattern pattern;
        pattern.kind_ = Kind::Off;
        return pattern;
    }

    /**
     * @brief Sine "breathing" between two colours.
     * @param troughColour Colour at the trough.
     * @param peakColour Colour at the peak.
     * @param periodMilliseconds Cycle length in ms, must be > 0.
     * @param phaseDegrees Phase offset in degrees, finite and within +/-360000.
     */
    static constexpr NeoPixelPattern pulse(const CRGB &troughColour, const CRGB &peakColour,
                                           uint32_t periodMilliseconds, float phaseDegrees = 0.0f)
    {
        NeoPixelPattern pattern;
        if (periodMilliseconds == 0 || !isPhaseUsable(phaseDegrees))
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

    /**
     * @brief Square-wave flash.
     * @param onColour Colour during the on phase.
     * @param offColour Colour during the off phase.
     * @param periodMilliseconds Cycle length in ms, must be > 0.
     * @param duty Fraction of the period spent on, in [0, 1].
     * @param repeats Number of cycles, or kRepeatForever. Ends on offColour.
     * @param phaseDegrees Phase offset in degrees, finite and within +/-360000.
     */
    static constexpr NeoPixelPattern flash(const CRGB &onColour, const CRGB &offColour = CRGB(0, 0, 0),
                                           uint32_t periodMilliseconds = 200, float duty = 0.5f,
                                           uint32_t repeats = kRepeatForever, float phaseDegrees = 0.0f)
    {
        NeoPixelPattern pattern;
        if (periodMilliseconds == 0 || !(duty >= 0.0f && duty <= 1.0f) || !isPhaseUsable(phaseDegrees))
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

    /**
     * @brief Gaussian "comet" travelling around the subset.
     * @param tailColour Colour away from the peak.
     * @param peakColour Colour at the peak pixel.
     * @param periodMilliseconds Time for one full pass in ms, must be > 0.
     * @param phaseDegrees Phase offset in degrees, finite and within +/-360000.
     * @param spread Gaussian sigma in pixels, or kAutomaticSpread (about a sixth of the subset).
     */
    static constexpr NeoPixelPattern wave(const CRGB &tailColour, const CRGB &peakColour,
                                          uint32_t periodMilliseconds, float phaseDegrees = 0.0f,
                                          float spread = kAutomaticSpread)
    {
        NeoPixelPattern pattern;
        if (periodMilliseconds == 0 || !isPhaseUsable(phaseDegrees))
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

    /** @return true if the pattern can be rendered. */
    constexpr bool isValid() const { return kind_ != Kind::Invalid; }

    /** @return true if the pattern changes over time. */
    constexpr bool isAnimated() const
    {
        return kind_ == Kind::Pulse || kind_ == Kind::Flash || kind_ == Kind::Wave;
    }

    /**
     * @brief Colour of one pixel.
     * @param pixelIndex Position within the subset.
     * @param pixelCount Subset length in pixels.
     * @param elapsedMilliseconds Time since the pattern was set.
     */
    CRGB colourAt(size_t pixelIndex, size_t pixelCount, uint32_t elapsedMilliseconds) const;

private:
    enum class Kind : uint8_t
    {
        Invalid,
        Solid,
        Off,
        Pulse,
        Flash,
        Wave
    };

    static constexpr float kDegreesPerTurn = 360.0f;
    static constexpr float kAngleStepsPerTurn = 65536.0f;
    static constexpr float kMaximumPhaseTurns = 1000.0f;

    /** @brief Rejects NaN, infinity and phases too large to reduce exactly. */
    static constexpr bool isPhaseUsable(float degrees)
    {
        const float turns = degrees / kDegreesPerTurn;
        return turns > -kMaximumPhaseTurns && turns < kMaximumPhaseTurns;
    }

    /** @return Fraction of a turn in [0, 1). */
    static constexpr float fractionOfTurn(float degrees)
    {
        float turns = degrees / kDegreesPerTurn;
        turns -= static_cast<float>(static_cast<int32_t>(turns));
        return turns < 0.0f ? turns + 1.0f : turns;
    }

    CRGB pulseColour(uint32_t elapsedMilliseconds) const;
    CRGB flashColour(uint32_t elapsedMilliseconds) const;
    CRGB waveColour(size_t pixelIndex, size_t pixelCount, uint32_t elapsedMilliseconds) const;

    Kind kind_ = Kind::Invalid;
    CRGB colourOne_ = CRGB(0, 0, 0);
    CRGB colourTwo_ = CRGB(0, 0, 0);
    uint32_t periodMilliseconds_ = 0;
    uint32_t phaseMilliseconds_ = 0;
    uint16_t phaseAngle_ = 0;
    float duty_ = 0.5f;
    uint32_t repeats_ = kRepeatForever;
    float spread_ = kAutomaticSpread;
};

/**
 * @brief Strip with named pixel subsets and per-subset patterns.
 *
 * Non-blocking and heap-free. Call update() each frame to recompute animated
 * patterns, then write() to push the buffer to the LEDs. Not interrupt-safe.
 * Instantiate through NeoPixelStrip, which owns the pixel buffer.
 */
class NeoPixelManager
{
public:
    using SubsetId = uint8_t;

    /** @brief Maximum number of subsets created with addSubset(). */
    static constexpr size_t kMaximumSubsets = 8;
    /** @brief Subset id addressing pixels not yet claimed by any subset. */
    static constexpr SubsetId kUnclaimed = UINT8_MAX;
    /** @brief addSubset() length meaning "all unclaimed pixels". */
    static constexpr size_t kRemainingPixels = SIZE_MAX;

    /** @return Number of pixels on the strip. */
    size_t size() const;

    /** @brief Read a pixel. @return OutOfRange if `index` >= size(). */
    NeoPixelResult getPixel(size_t index, CRGB &colour) const;

    /** @brief Set a pixel in the buffer. @return OutOfRange if `index` >= size(). */
    NeoPixelResult setPixel(size_t index, const CRGB &colour);

    /**
     * @brief Push the buffer to the LEDs.
     * @note FastLED.show() blocks for about 30 microseconds per pixel and
     *       may disable interrupts on some platforms.
     */
    void write();

    /**
     * @brief Claim the next contiguous block of pixels.
     * @param[out] subsetId Receives the new subset id.
     * @param length Pixel count, or kRemainingPixels for all unclaimed pixels.
     * @return OutOfRange if `length` exceeds the unclaimed pixels,
     *         SubsetTableFull if kMaximumSubsets subsets exist.
     */
    NeoPixelResult addSubset(SubsetId &subsetId, size_t length = kRemainingPixels);

    /** @return Pixels not yet claimed by any subset. */
    size_t remainingPixels() const;

    /**
     * @brief Length of a subset.
     * @param subsetId Id from addSubset(), or kUnclaimed.
     * @param[out] length Receives the pixel count.
     * @return UnknownSubset if the id does not exist.
     */
    NeoPixelResult subsetLength(SubsetId subsetId, size_t &length) const;

    /** @brief Stop all patterns and blank every pixel. Subsets remain valid. */
    void clear();

    /** @brief clear(), and forget all subsets. */
    void reset();

    /**
     * @brief Attach a pattern to a subset, replacing any existing one, and render it.
     * @param pattern Valid pattern.
     * @param subsetId Id from addSubset(), or kUnclaimed.
     * @return InvalidPattern or UnknownSubset on failure.
     */
    NeoPixelResult setPattern(const NeoPixelPattern &pattern, SubsetId subsetId = kUnclaimed);

    /** @brief Remove all patterns. Pixels are left unchanged. */
    void clearPatterns();

    /** @brief Recompute animated patterns into the buffer. Call write() to display. */
    void update();

protected:
    /**
     * @param pixels Buffer of `pixelCount` pixels, owned by the caller.
     * @param pixelCount Number of pixels, must be <= UINT16_MAX.
     */
    NeoPixelManager(CRGB *pixels, size_t pixelCount);

private:
    struct SubsetRange
    {
        size_t start = 0;
        size_t length = 0;
    };
    struct PatternSlot
    {
        NeoPixelPattern pattern;
        uint32_t startMilliseconds = 0;
        bool active = false;
    };

    static size_t slotIndex(SubsetId subsetId);
    NeoPixelResult resolveRange(SubsetId subsetId, SubsetRange &range) const;
    void render(SubsetId subsetId, const PatternSlot &slot, uint32_t elapsedMilliseconds);

    CRGB *pixels_;
    size_t pixelCount_;
    SubsetRange subsets_[kMaximumSubsets];
    size_t subsetCount_ = 0;
    size_t cursor_ = 0;
    PatternSlot slots_[kMaximumSubsets + 1];
};

/**
 * @brief NeoPixelManager that owns its pixel buffer and registers it with FastLED.
 *
 * Drives a WS2812 strip. To use another chipset, change the type in begin().
 *
 * @tparam DataPin Data pin, compile-time constant.
 * @tparam PixelCount Number of pixels, 1 to 65535.
 * @tparam ColourOrder FastLED colour order.
 */
template <uint8_t DataPin, size_t PixelCount, EOrder ColourOrder = GRB>
class NeoPixelStrip : public NeoPixelManager
{
    static_assert(PixelCount > 0, "PixelCount must be positive");
    static_assert(PixelCount <= UINT16_MAX, "PixelCount must fit in 16 bits");

public:
    NeoPixelStrip() : NeoPixelManager(buffer_, PixelCount) {}
    NeoPixelStrip(const NeoPixelStrip &) = delete;
    NeoPixelStrip &operator=(const NeoPixelStrip &) = delete;

    /**
     * @brief Register the strip with FastLED and blank it.
     * @return AlreadyStarted if called more than once.
     */
    NeoPixelResult begin()
    {
        if (started_)
        {
            return NeoPixelResult::AlreadyStarted;
        }
        FastLED.addLeds<WS2812, DataPin, ColourOrder>(buffer_, PixelCount);
        started_ = true;
        clear();
        return NeoPixelResult::Ok;
    }

private:
    CRGB buffer_[PixelCount];
    bool started_ = false;
};
