/**
 * @file managers.h
 * @brief State managers: snap groups, presets, looper transport, stomps and value targets.
 *
 * Each manager consumes a ControlAction, updates its state, and exposes the resulting
 * MidiMessage and NeoPixelPattern. Non-blocking, heap-free, not interrupt-safe.
 * The MidiMap, PatternMap and value parameter array are held by reference and must outlive
 * the managers. Returned message and pattern references stay valid for that lifetime, so
 * pattern addresses can be compared to detect a change.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "control_hardware.h"
#include "manager_config.h"
#include "midi.h"
#include "neopixel_manager.h"

/**
 * @brief Tracks the active snap group and each group's secondary value.
 *
 * Snaps 1 to 8 form four groups of two. Pressing the active group again toggles between
 * its two snaps. Only one group is active at a time.
 */
class SnapManager
{
public:
    /**
     * @param midiMap Messages to send.
     * @param patternMap LED patterns.
     * @param defaultSnap Snap (1 to 8) selected at start-up and by reset().
     */
    SnapManager(const MidiMap& midiMap, const PatternMap& patternMap, uint8_t defaultSnap = 1);

    /** @brief Validate configuration. @return None or SnapDefault (falls back to snap 1). */
    ConfigError begin();

    /** @brief Clear all secondary values and reselect the default snap. */
    void reset();

    /** @brief Apply a snap group press. @return None or InvalidAction. */
    ConfigError executeAction(ControlAction action);

    /** @brief Message sent before a snap when mode messages are enabled. */
    const MidiMessage& snapModeMessage() const;

    /** @brief Message for the current snap. */
    const MidiMessage& message() const;

    /** @brief Current snap, 1 to 8. */
    uint8_t value() const;

    /** @brief Active snap pattern for the active group, otherwise the passive pattern. */
    const NeoPixelPattern& pattern(LedMode ledMode) const;

private:
    const MidiMap& midiMap_;
    const PatternMap& patternMap_;
    uint8_t defaultSnap_;
    bool defaultValid_;
    bool secondary_[manager_limits::kSnapGroupCount];
    size_t activeGroup_;
    uint8_t value_;
};

/** @brief Current preset number with wrap-around. */
class PresetManager
{
public:
    /**
     * @param midiMap Messages to send.
     * @param presetCount Number of presets, at least 1 (smaller values become 1).
     * @param initial Starting preset, clamped to 1 to presetCount.
     */
    PresetManager(const MidiMap& midiMap, uint8_t presetCount = 8, uint8_t initial = 1);

    /** @brief Message sent when entering preset mode. */
    const MidiMessage& presetModeMessage() const;

    /** @brief Apply PresetUp or PresetDown. @return None or InvalidAction. */
    ConfigError executeAction(ControlAction action);

    /** @brief Message for the latest action. */
    const MidiMessage& message() const;

    /** @brief Current preset, 1 to presetCount. */
    uint8_t value() const;

private:
    const MidiMap& midiMap_;
    uint8_t presetCount_;
    uint8_t value_;
    const MidiMessage* message_;
};

/** @brief Looper transport state. */
enum class LooperState : uint8_t
{
    Empty,
    Recording,
    Playing,
    Overdubbing,
    Stopped
};

/** @brief Loop transport state machine: record, play, overdub and stop. */
class LooperManager
{
public:
    LooperManager(const MidiMap& midiMap, const PatternMap& patternMap);

    /** @brief True if the looper action has a message. False for non-looper actions. */
    bool isAssigned(ControlAction action) const;

    /**
     * @brief Advance the state machine.
     * @return None, InvalidAction (not a looper action) or LooperUnconfigured (no message
     *         assigned; state is unchanged).
     */
    ConfigError executeAction(ControlAction action);

    /** @brief Message for the latest action. */
    const MidiMessage& message() const;

    /** @brief Current transport state. */
    LooperState state() const;

    /** @brief Pattern for the current state. */
    const NeoPixelPattern& pattern() const;

private:
    const MidiMessage* messageFor(ControlAction action) const;

    const MidiMap& midiMap_;
    const PatternMap& patternMap_;
    LooperState state_;
    const MidiMessage* message_;
};

/** @brief Four independent on/off stomps. Each press toggles one stomp. */
class StompManager
{
public:
    StompManager(const MidiMap& midiMap, const PatternMap& patternMap);

    /** @brief True if the stomp has on and off messages. False for non-stomp actions. */
    bool isAssigned(ControlAction action) const;

    /** @brief True if the stomp is on. False for non-stomp actions. */
    bool isOn(ControlAction action) const;

    /**
     * @brief Toggle a stomp.
     * @return None, InvalidAction (not a stomp action) or StompUnconfigured (no messages
     *         assigned; state is unchanged).
     */
    ConfigError executeAction(ControlAction action);

    /** @brief On or off message for the most recently toggled stomp. */
    const MidiMessage& message() const;

    /** @brief Stomp pattern while on, otherwise a shared off pattern. */
    const NeoPixelPattern& pattern(LedMode ledMode) const;

private:
    const MidiMap& midiMap_;
    const PatternMap& patternMap_;
    bool states_[manager_limits::kStompCount];
    size_t lastIndex_;
};

/** @brief Selects among value parameters and adjusts the selected value with acceleration. */
class ValueManager
{
public:
    /**
     * @param midiMap Supplies the default channel.
     * @param parameters Array owned by the caller. Values are updated in place.
     * @param parameterCount Number of entries in @p parameters.
     */
    ValueManager(const MidiMap& midiMap, ValueParameter* parameters, size_t parameterCount);

    /** @brief Construct from a fixed-size array. */
    template <size_t Count>
    ValueManager(const MidiMap& midiMap, ValueParameter (&parameters)[Count])
        : ValueManager(midiMap, parameters, Count)
    {
    }

    /**
     * @brief Validate the parameters.
     * @return None, ValueUnconfigured (empty) or ValueRange (bad CC, channel, range or step).
     */
    ConfigError begin();

    /**
     * @brief Select the next parameter, or step the selected value.
     *
     * Encoder steps within 40 ms of the previous step are multiplied by 4, within 80 ms by 2.
     * @return None, InvalidAction (not a value action) or ValueUnconfigured (begin() not successful).
     */
    ConfigError executeAction(ControlAction action);

    /** @brief The selected parameter. Valid only after a successful begin(). */
    const ValueParameter& current() const;

    /** @brief Control change for the selected parameter, or an invalid message before begin(). */
    MidiMessage message() const;

private:
    const MidiMap& midiMap_;
    ValueParameter* parameters_;
    size_t parameterCount_;
    size_t index_;
    bool ready_;
    bool hasStepped_;
    uint32_t lastStepMilliseconds_;
};
