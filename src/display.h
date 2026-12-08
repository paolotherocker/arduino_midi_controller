/**
 * @file display.h
 * @brief Display interface, a four-digit TM1637 implementation and a no-op display.
 */
#pragma once

#include <Arduino.h>
#include <TM1637Display.h>

/** Outcome of a display operation. */
enum class DisplayResult : uint8_t {
    Ok,                ///< Operation succeeded.
    InvalidArgument,   ///< An argument or configuration value is out of range.
    UnsupportedLabel,  ///< The display cannot render the value label.
};

/** A value target and its current value, for a transient read-out. */
struct ValueReadout {
    char label;     ///< Single character identifying the target, e.g. 'V'.
    uint8_t value;  ///< Current value, 0 to 127.
};

/**
 * @brief Interface between the controller and a physical display.
 *
 * Implementations decide what to show and when. Methods are non-blocking
 * apart from the short bus transfer needed for a change; nothing is
 * written when nothing changed. Not interrupt-safe; call from loop() only.
 */
class Display {
public:
    /**
     * @brief Updates the display. Call every control cycle.
     * @param preset Current preset number, from 1.
     * @param snap Current snap number, 1 to 8.
     * @param touchedValue Value target selected or changed this cycle, or
     *        nullptr if none. Copied; need not outlive the call.
     * @param nowMilliseconds Current time from millis().
     * @return Ok, or the reason the update was rejected.
     */
    virtual DisplayResult refresh(uint8_t preset,
                                  uint8_t snap,
                                  const ValueReadout* touchedValue,
                                  uint32_t nowMilliseconds) = 0;

    /**
     * @brief Shows an error code and latches it.
     *
     * Later refresh() calls leave the display unchanged.
     * @param code Error code, 0 to 255.
     * @return Ok, or the reason the update was rejected.
     */
    virtual DisplayResult showError(uint8_t code) = 0;

protected:
    ~Display() = default;  ///< Not deletable through the interface.
};

/**
 * @brief Shows the preset and snap as "pp-s", a value read-out for a
 * short time after a target is touched, and a latched error code.
 *
 * Uses the TM1637 library by Avishay Orpaz. Segments are written only
 * when the content changes, because the library bit-bangs the bus.
 */
class Tm1637StatusDisplay final : public Display {
public:
    static constexpr uint8_t kDigitCount = 4;
    static constexpr uint8_t kMaximumBrightness = 7;
    static constexpr uint8_t kDefaultBrightness = 3;
    static constexpr uint32_t kDefaultHangDurationMilliseconds = 1000;

    /**
     * @param driver TM1637 driver. Must outlive this object.
     * @param hangDurationMilliseconds Time a value read-out stays shown
     *        after its target was last touched, in milliseconds.
     * @param brightness Brightness, 0 to 7.
     */
    explicit Tm1637StatusDisplay(
        TM1637Display& driver,
        uint32_t hangDurationMilliseconds = kDefaultHangDurationMilliseconds,
        uint8_t brightness = kDefaultBrightness);

    /**
     * @brief Applies brightness and blanks the display.
     * @return Ok, or InvalidArgument if the brightness is above 7.
     * @note The driver does not report bus errors.
     */
    DisplayResult begin();

    /**
     * @brief Shows "pp-s", or the value read-out while it is current.
     *
     * Presets above 99 show as 99. Does nothing once an error is shown.
     * @return InvalidArgument if snap is above 9, UnsupportedLabel if the
     *         label has no segment pattern; the display is left unchanged.
     */
    DisplayResult refresh(uint8_t preset,
                          uint8_t snap,
                          const ValueReadout* touchedValue,
                          uint32_t nowMilliseconds) override;

    /** @brief Shows "Eccc" and latches it. Codes are zero padded. */
    DisplayResult showError(uint8_t code) override;

private:
    void writeIfChanged(const uint8_t (&segments)[kDigitCount]);

    TM1637Display& driver_;
    const uint32_t hangDurationMilliseconds_;
    const uint8_t brightness_;
    ValueReadout valueReadout_;
    uint32_t valueTouchedAtMilliseconds_;
    bool valueActive_;
    bool errorLatched_;
    bool shownValid_;
    uint8_t shownSegments_[kDigitCount];
};

/**
 * @brief A TM1637 driver and its status display as one object.
 *
 * Construction configures the pins, so create it only when the display is fitted.
 * Same constructor signature as NullDisplay.
 */
class Tm1637Panel final : public Display {
public:
    /**
     * @param clockPin TM1637 CLK pin.
     * @param dataPin TM1637 DIO pin.
     * @param hangDurationMilliseconds Value read-out time, in milliseconds.
     * @param brightness Brightness, 0 to 7.
     */
    Tm1637Panel(uint8_t clockPin,
                uint8_t dataPin,
                uint32_t hangDurationMilliseconds,
                uint8_t brightness)
        : driver_(clockPin, dataPin),
          status_(driver_, hangDurationMilliseconds, brightness)
    {
    }

    Tm1637Panel(const Tm1637Panel&) = delete;
    Tm1637Panel& operator=(const Tm1637Panel&) = delete;

    /** @brief See Tm1637StatusDisplay::begin(). */
    DisplayResult begin() { return status_.begin(); }

    DisplayResult refresh(uint8_t preset,
                          uint8_t snap,
                          const ValueReadout* touchedValue,
                          uint32_t nowMilliseconds) override
    {
        return status_.refresh(preset, snap, touchedValue, nowMilliseconds);
    }

    DisplayResult showError(uint8_t code) override { return status_.showError(code); }

private:
    TM1637Display driver_;
    Tm1637StatusDisplay status_;
};

/** @brief Display that does nothing, for boards without a display. Never touches a pin. */
class NullDisplay final : public Display {
public:
    /** @brief Arguments are ignored. They match Tm1637Panel so the two are interchangeable. */
    NullDisplay(uint8_t, uint8_t, uint32_t, uint8_t) {}

    NullDisplay(const NullDisplay&) = delete;
    NullDisplay& operator=(const NullDisplay&) = delete;

    /** @return Always Ok. */
    DisplayResult begin() { return DisplayResult::Ok; }

    /** @return Always Ok. */
    DisplayResult refresh(uint8_t, uint8_t, const ValueReadout*, uint32_t) override
    {
        return DisplayResult::Ok;
    }

    /** @return Always Ok. */
    DisplayResult showError(uint8_t) override { return DisplayResult::Ok; }
};
