/**
 * @file midi_controller.cpp
 * @brief Implementation of MidiController.
 */
#include "midi_controller.h"

namespace
{
    constexpr uint32_t kMessageIntervalMilliseconds = 8;
    constexpr uint32_t kOutputSyncDelayMilliseconds = 500;

    bool inRange(uint8_t value, uint8_t first, uint8_t last)
    {
        return value >= first && value <= last;
    }

    bool isSnapAction(ControlAction action)
    {
        return inRange(static_cast<uint8_t>(action), static_cast<uint8_t>(ControlAction::Snap1And2),
                       static_cast<uint8_t>(ControlAction::Snap7And8));
    }

    bool isLooperAction(ControlAction action)
    {
        return inRange(static_cast<uint8_t>(action), static_cast<uint8_t>(ControlAction::LooperRecordOverdub),
                       static_cast<uint8_t>(ControlAction::LooperClear));
    }

    bool isValueAction(ControlAction action)
    {
        return inRange(static_cast<uint8_t>(action), static_cast<uint8_t>(ControlAction::ValueUp),
                       static_cast<uint8_t>(ControlAction::ValueDisplay));
    }

    bool isStompAction(ControlAction action)
    {
        return inRange(static_cast<uint8_t>(action), static_cast<uint8_t>(ControlAction::Stomp1),
                       static_cast<uint8_t>(ControlAction::Stomp4));
    }

    bool isSnapMode(LedMode mode)
    {
        return inRange(static_cast<uint8_t>(mode), static_cast<uint8_t>(LedMode::Snap1And2),
                       static_cast<uint8_t>(LedMode::Snap7And8));
    }

    bool isStompMode(LedMode mode)
    {
        return inRange(static_cast<uint8_t>(mode), static_cast<uint8_t>(LedMode::Stomp1),
                       static_cast<uint8_t>(LedMode::Stomp4));
    }

    static_assert(static_cast<uint8_t>(ControlAction::LooperClear) -
                          static_cast<uint8_t>(ControlAction::LooperRecordOverdub) ==
                      3,
                  "Looper actions must be contiguous");
    static_assert(static_cast<uint8_t>(ControlAction::ValueDisplay) -
                          static_cast<uint8_t>(ControlAction::ValueUp) ==
                      3,
                  "Value actions must be contiguous");
} // namespace

MidiController::MidiController(const MidiControllerConfig &config)
    : config_(config),
      snap_(config.midiMap, config.patternMap, config.defaultSnap),
      preset_(config.midiMap, config.presetCount),
      looper_(config.midiMap, config.patternMap),
      stomp_(config.midiMap, config.patternMap),
      value_(config.midiMap, config.valueParameters, config.valueParameterCount),
      appliedPatterns_{},
      queue_{},
      queueHead_(0),
      queueCount_(0),
      lastSendMilliseconds_(0),
      outputWasReady_(false),
      snapSyncPending_(false),
      outputReadyMilliseconds_(0),
      halted_(false),
      lastSendFailed_(false),
      lastDisplayFailed_(false)
{
}

bool MidiController::begin()
{
    // Setting a pattern fails for a subset that does not exist on the strip.
    const NeoPixelPattern off = NeoPixelPattern::off();
    for (size_t index = 0; index < config_.ledModeCount; ++index)
    {
        if (!config_.pixels.setPattern(off, static_cast<NeoPixelManager::SubsetId>(index)))
        {
            halt();
            return false;
        }
    }
    return true;
}

bool MidiController::error() const
{
    return halted_;
}

bool MidiController::lastSendFailed() const
{
    return lastSendFailed_;
}

bool MidiController::lastDisplayFailed() const
{
    return lastDisplayFailed_;
}

void MidiController::halt()
{
    halted_ = true;
    config_.pixels.clear();
    config_.pixels.write();
    // The halt is already latched; a display fault cannot be reported any further.
    config_.display.showError(kHaltDisplayCode);
}

bool MidiController::enqueue(const MidiMessage &message)
{
    if (queueCount_ >= kMessageQueueCapacity)
    {
        return false;
    }
    const size_t tail = (queueHead_ + queueCount_) % kMessageQueueCapacity;
    queue_[tail] = message;
    ++queueCount_;
    return true;
}

bool MidiController::queueSnap()
{
    if (config_.sendModeMessage && !enqueue(snap_.snapModeMessage()))
    {
        return false;
    }
    return enqueue(snap_.message());
}

// Returns true if the action was applied and its messages were queued.
bool MidiController::handleAction(ControlAction action)
{
    if (isSnapAction(action))
    {
        return snap_.executeAction(action) && queueSnap();
    }
    if (action == ControlAction::PresetUp || action == ControlAction::PresetDown)
    {
        if (!preset_.executeAction(action))
        {
            return false;
        }
        const bool presetQueued = enqueue(preset_.message());
        snap_.reset();
        return presetQueued && enqueue(snap_.message());
    }
    if (isLooperAction(action))
    {
        return looper_.executeAction(action) && enqueue(looper_.message());
    }
    if (isStompAction(action))
    {
        return stomp_.executeAction(action) && enqueue(stomp_.message());
    }
    if (isValueAction(action))
    {
        return value_.executeAction(action) && enqueue(value_.message());
    }
    return true;
}

const NeoPixelPattern *MidiController::patternFor(LedMode ledMode) const
{
    if (isSnapMode(ledMode))
    {
        return &snap_.pattern(ledMode);
    }
    if (isStompMode(ledMode))
    {
        return &stomp_.pattern(ledMode);
    }
    if (ledMode == LedMode::Looper)
    {
        return &looper_.pattern();
    }
    return nullptr;
}

void MidiController::refreshLeds()
{
    // Re-applying an unchanged pattern would restart its animation clock.
    for (size_t index = 0; index < config_.ledModeCount; ++index)
    {
        const NeoPixelPattern *pattern = patternFor(config_.ledModes[index]);
        if (pattern == nullptr || pattern == appliedPatterns_[index])
        {
            continue;
        }
        if (config_.pixels.setPattern(*pattern, static_cast<NeoPixelManager::SubsetId>(index)))
        {
            appliedPatterns_[index] = pattern;
        }
    }
}

void MidiController::syncOutputState(uint32_t nowMilliseconds)
{
    const bool isReady = config_.output.isReady();
    if (isReady && !outputWasReady_)
    {
        outputReadyMilliseconds_ = nowMilliseconds;
        snapSyncPending_ = true;
    }
    else if (!isReady)
    {
        snapSyncPending_ = false;
    }
    outputWasReady_ = isReady;

    if (snapSyncPending_ &&
        static_cast<uint32_t>(nowMilliseconds - outputReadyMilliseconds_) >= kOutputSyncDelayMilliseconds)
    {
        snapSyncPending_ = false;
        if (!queueSnap())
        {
            halt();
        }
    }
}

void MidiController::sendNextMessage(uint32_t nowMilliseconds)
{
    if (queueCount_ == 0 ||
        static_cast<uint32_t>(nowMilliseconds - lastSendMilliseconds_) <= kMessageIntervalMilliseconds)
    {
        return;
    }
    lastSendMilliseconds_ = nowMilliseconds;

    // Messages are discarded while the host is absent so the queue cannot overflow.
    if (config_.output.isReady())
    {
        lastSendFailed_ = !config_.output.send(queue_[queueHead_]);
        if (lastSendFailed_)
        {
            return;
        }
    }
    queueHead_ = (queueHead_ + 1) % kMessageQueueCapacity;
    --queueCount_;
}

void MidiController::update()
{
    if (halted_)
    {
        return;
    }
    const uint32_t now = millis();
    config_.output.update();
    syncOutputState(now);
    if (halted_)
    {
        return;
    }

    ValueReadout readout{};
    const ValueReadout *touchedValue = nullptr;
    for (size_t index = 0; index < config_.controlCount; ++index)
    {
        const ControlAction action = config_.controls[index]->update();
        if (action == ControlAction::None)
        {
            continue;
        }
        if (!handleAction(action))
        {
            halt();
            return;
        }
        if (isValueAction(action))
        {
            const ValueParameter &parameter = value_.current();
            readout.label = parameter.label;
            readout.value = parameter.value;
            touchedValue = &readout;
        }
    }

    refreshLeds();
    lastDisplayFailed_ = !config_.display.refresh(preset_.value(), snap_.value(), touchedValue, now);
    config_.pixels.update();
    config_.pixels.write();
    sendNextMessage(now);
}
