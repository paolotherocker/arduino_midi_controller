/**
 * @file midi_controller.h
 * @brief Top-level controller: polls controls, drives the managers, sends MIDI, refreshes LEDs and display.
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "control_hardware.h"
#include "display.h"
#include "manager_config.h"
#include "managers.h"
#include "midi.h"
#include "neopixel_manager.h"

/**
 * @brief Dependencies and options for MidiController.
 *
 * Every referenced object and array is owned by the caller and must outlive the controller.
 * Members are listed in initialisation order. Nothing is validated, so every precondition
 * below must hold.
 */
struct MidiControllerConfig
{
    MidiOutput &output;                        ///< Transport for queued messages.
    NeoPixelManager &pixels;                   ///< LED strip.
    Display &display;                          ///< Status display.
    const MidiMap &midiMap;                    ///< Messages and default channel. Must be fully valid.
    const PatternMap &patternMap;              ///< LED patterns. Must be fully valid.
    Control *const *controls;                  ///< Controls to poll. Entries must not be null.
    size_t controlCount;                       ///< Number of entries in @p controls.
    const LedMode *ledModes = nullptr;         ///< Mode of each NeoPixel subset, by subset id.
    size_t ledModeCount = 0;                   ///< Number of entries in @p ledModes, at most NeoPixelManager::kMaximumSubsets.
    ValueParameter *valueParameters = nullptr; ///< Value targets. Values are updated in place and must be in range.
    size_t valueParameterCount = 0;            ///< Number of entries in @p valueParameters. At least 1 if any control reports a value action.
    uint8_t presetCount = 8;                   ///< Number of presets.
    uint8_t defaultSnap = 1;                   ///< Snap (1 to 8) at start-up and after each preset change.
    bool sendModeMessage = false;              ///< Send the snap mode message before each snap message.
};

/**
 * @brief Generates MIDI from control actions and keeps LEDs and display in step.
 *
 * Non-blocking, heap-free, not interrupt-safe. Call begin() once after the output, strip,
 * display and controls have been started, then update() every loop() iteration. The current
 * snap is queued once the output has been ready for 500 ms. Messages are sent at most one
 * per 8 ms from a 32-entry queue.
 *
 * If the message queue overflows or an action is rejected by its manager, the strip is
 * blanked, the display shows "E001" and the controller halts: update() does nothing.
 */
class MidiController
{
public:
    /** @brief Number of queued messages that halts the controller when exceeded. */
    static constexpr size_t kMessageQueueCapacity = 32;

    /** @brief Code shown on the display when the controller halts. */
    static constexpr uint8_t kHaltDisplayCode = 1;

    /** @param config Dependencies and options. Copied; referenced objects are not. */
    explicit MidiController(const MidiControllerConfig &config);

    MidiController(const MidiController &) = delete;
    MidiController &operator=(const MidiController &) = delete;

    /**
     * @brief Blank the LED subsets.
     * @return true on success, false if a subset in the LED mode list does not exist on the
     *         strip. The controller is then halted.
     */
    bool begin();

    /** @brief Poll once, then refresh LEDs, display and MIDI output. No effect after a halt. */
    void update();

    /** @brief True once the controller has halted. */
    bool error() const;

    /** @brief True if the latest transport send attempt failed. */
    bool lastSendFailed() const;

    /** @brief True if the latest display refresh failed. */
    bool lastDisplayFailed() const;

private:
    void halt();

    bool enqueue(const MidiMessage &message);
    bool queueSnap();
    bool handleAction(ControlAction action);
    void refreshLeds();
    void syncOutputState(uint32_t nowMilliseconds);
    void sendNextMessage(uint32_t nowMilliseconds);
    const NeoPixelPattern *patternFor(LedMode ledMode) const;

    MidiControllerConfig config_;
    SnapManager snap_;
    PresetManager preset_;
    LooperManager looper_;
    StompManager stomp_;
    ValueManager value_;

    const NeoPixelPattern *appliedPatterns_[NeoPixelManager::kMaximumSubsets];
    MidiMessage queue_[kMessageQueueCapacity];
    size_t queueHead_;
    size_t queueCount_;
    uint32_t lastSendMilliseconds_;

    bool outputWasReady_;
    bool snapSyncPending_;
    uint32_t outputReadyMilliseconds_;

    bool halted_;
    bool lastSendFailed_;
    bool lastDisplayFailed_;
};
