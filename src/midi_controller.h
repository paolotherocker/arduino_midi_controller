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
    MidiDevice &device;                        ///< MIDI transport.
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
    MidiPairing *pairing = nullptr;            ///< Transport pairing control. Required if any control reports BluetoothPairing.
};

/**
 * @brief Generates MIDI from control actions and keeps LEDs and display in step.
 *
 * Non-blocking, heap-free, not interrupt-safe. Call begin() once after the device, strip,
 * display and controls have been started, then update() every loop() iteration. The current
 * snap is queued once the device has been ready for 500 ms.
 *
 * Messages are sent at most one per 8 ms from a 32-entry queue. A message the transport
 * rejects is dropped at once and reported by lastSendFailed(). When a control change is
 * queued, a pending control change for the same channel and controller is removed and the
 * new one is added at the back, so messages are sent in the order the actions occurred
 * (for example a preset change is always sent before the snap reset that follows it).
 * When the queue is full, the oldest queued control change is dropped, or failing that the
 * oldest message. A drop is reported by lastMessageDropped().
 *
 * The display and the LED strip are refreshed together at 60 Hz, on every frame. While the
 * pairing window is open, every LED subset shows PatternMap::bluetoothPairing. BluetoothPairing toggles
 * the window and any other control action closes it.
 *
 * If an action is rejected by its manager, the strip is blanked, the display shows "E001"
 * and the controller halts: update() does nothing.
 */
class MidiController
{
public:
    /** @brief Number of messages the queue can hold. */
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

    /** @brief True if the latest transport send attempt failed. The message was dropped. */
    bool lastSendFailed() const;

    /** @brief True if the latest display refresh failed. */
    bool lastDisplayFailed() const;

    /** @brief True if the latest update() dropped a queued message to make room. */
    bool lastMessageDropped() const;

private:
    void halt();

    void enqueue(const MidiMessage &message);
    void removeSuperseded(const MidiMessage &message);
    void dropOldest();
    void removeQueued(size_t offset);
    void queueSnap();
    bool handleAction(ControlAction action);
    void refreshLeds();
    void renderFrame(uint32_t nowMilliseconds);
    void syncDeviceState(uint32_t nowMilliseconds);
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

    bool deviceWasReady_;
    bool snapSyncPending_;
    uint32_t deviceReadyMilliseconds_;

    bool halted_;
    bool lastSendFailed_;
    bool lastDisplayFailed_;
    bool lastMessageDropped_;

    ValueReadout pendingReadout_;
    bool hasPendingReadout_;
    uint32_t lastFrameMicroseconds_;
};
