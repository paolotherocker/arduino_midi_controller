/**
 * @file midi_controller.cpp
 * @brief Implementation of MidiController.
 */
#include "midi_controller.h"

namespace
{
    constexpr uint32_t kMessageIntervalMilliseconds = 8;
    constexpr uint32_t kDeviceSyncDelayMilliseconds = 500;
    constexpr uint32_t kFrameRateHertz = 60;
    constexpr uint32_t kMicrosecondsPerSecond = 1000000;
    constexpr uint32_t kFrameIntervalMicroseconds = kMicrosecondsPerSecond / kFrameRateHertz;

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

    bool isSameController(const MidiMessage &first, const MidiMessage &second)
    {
        return first.type() == MidiMessageType::ControlChange &&
               second.type() == MidiMessageType::ControlChange &&
               first.channel() == second.channel() &&
               first.firstData() == second.firstData();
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
      deviceWasReady_(false),
      snapSyncPending_(false),
      deviceReadyMilliseconds_(0),
      halted_(false),
      lastSendFailed_(false),
      lastDisplayFailed_(false),
      lastMessageDropped_(false),
      pendingReadout_{},
      hasPendingReadout_(false),
      lastFrameMicroseconds_(0)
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

bool MidiController::lastMessageDropped() const
{
    return lastMessageDropped_;
}

void MidiController::halt()
{
    halted_ = true;
    config_.pixels.clear();
    config_.pixels.write();
    // The halt is already latched; a display fault cannot be reported any further.
    config_.display.showError(kHaltDisplayCode);
}

void MidiController::removeSuperseded(const MidiMessage &message)
{
    for (size_t offset = 0; offset < queueCount_; ++offset)
    {
        if (isSameController(queue_[(queueHead_ + offset) % kMessageQueueCapacity], message))
        {
            removeQueued(offset);
            return;
        }
    }
}

void MidiController::removeQueued(size_t offset)
{
    for (size_t index = offset; index + 1 < queueCount_; ++index)
    {
        queue_[(queueHead_ + index) % kMessageQueueCapacity] =
            queue_[(queueHead_ + index + 1) % kMessageQueueCapacity];
    }
    --queueCount_;
}

void MidiController::dropOldest()
{
    size_t victim = 0;
    for (size_t offset = 0; offset < queueCount_; ++offset)
    {
        if (queue_[(queueHead_ + offset) % kMessageQueueCapacity].type() == MidiMessageType::ControlChange)
        {
            victim = offset;
            break;
        }
    }
    removeQueued(victim);
    lastMessageDropped_ = true;
}

void MidiController::enqueue(const MidiMessage &message)
{
    // The older value is obsolete. Re-queueing at the back keeps the order of actions.
    removeSuperseded(message);
    if (queueCount_ >= kMessageQueueCapacity)
    {
        dropOldest();
    }
    queue_[(queueHead_ + queueCount_) % kMessageQueueCapacity] = message;
    ++queueCount_;
}

void MidiController::queueSnap()
{
    if (config_.sendModeMessage)
    {
        enqueue(snap_.snapModeMessage());
    }
    enqueue(snap_.message());
}

// Returns true if the action was applied and its messages were queued.
bool MidiController::handleAction(ControlAction action)
{
    // The pairing action toggles the window. Any other action closes it, so it never stays
    // open while the controller is played.
    if (config_.pairing != nullptr)
    {
        if (action == ControlAction::BluetoothPairing && !config_.pairing->isPairing())
        {
            config_.pairing->startPairing();
        }
        else
        {
            config_.pairing->stopPairing();
        }
    }
    if (isSnapAction(action))
    {
        if (!snap_.executeAction(action))
        {
            return false;
        }
        queueSnap();
        return true;
    }
    if (action == ControlAction::PresetUp || action == ControlAction::PresetDown)
    {
        if (!preset_.executeAction(action))
        {
            return false;
        }
        enqueue(preset_.message());
        snap_.reset();
        enqueue(snap_.message());
        return true;
    }
    if (isLooperAction(action))
    {
        if (!looper_.executeAction(action))
        {
            return false;
        }
        enqueue(looper_.message());
        return true;
    }
    if (isStompAction(action))
    {
        if (!stomp_.executeAction(action))
        {
            return false;
        }
        enqueue(stomp_.message());
        return true;
    }
    if (isValueAction(action))
    {
        if (!value_.executeAction(action))
        {
            return false;
        }
        enqueue(value_.message());
        return true;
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
    const bool isPairing = config_.pairing != nullptr && config_.pairing->isPairing();
    for (size_t index = 0; index < config_.ledModeCount; ++index)
    {
        const NeoPixelPattern *pattern =
            isPairing ? &config_.patternMap.bluetoothPairing : patternFor(config_.ledModes[index]);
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

void MidiController::renderFrame(uint32_t nowMilliseconds)
{
    const uint32_t nowMicroseconds = micros();
    if (static_cast<uint32_t>(nowMicroseconds - lastFrameMicroseconds_) < kFrameIntervalMicroseconds)
    {
        return;
    }
    lastFrameMicroseconds_ = nowMicroseconds;

    // A value touched between frames is held until the next frame so it is not lost.
    const ValueReadout *touchedValue = hasPendingReadout_ ? &pendingReadout_ : nullptr;
    lastDisplayFailed_ = !config_.display.refresh(preset_.value(), snap_.value(), touchedValue, nowMilliseconds);
    hasPendingReadout_ = false;

    config_.pixels.update();
    config_.pixels.write();
}

void MidiController::syncDeviceState(uint32_t nowMilliseconds)
{
    const bool isReady = config_.device.isReady();
    if (isReady && !deviceWasReady_)
    {
        deviceReadyMilliseconds_ = nowMilliseconds;
        snapSyncPending_ = true;
    }
    else if (!isReady)
    {
        snapSyncPending_ = false;
    }
    deviceWasReady_ = isReady;

    if (snapSyncPending_ &&
        static_cast<uint32_t>(nowMilliseconds - deviceReadyMilliseconds_) >= kDeviceSyncDelayMilliseconds)
    {
        snapSyncPending_ = false;
        queueSnap();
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

    // The message leaves the queue whether or not it was sent. A rejected message is not
    // retried, and messages are discarded while the host is absent.
    if (config_.device.isReady())
    {
        lastSendFailed_ = !config_.device.send(queue_[queueHead_]);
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
    lastMessageDropped_ = false;
    const uint32_t now = millis();
    // Incoming messages are read and discarded until they are handled.
    MidiMessage discarded;
    while (config_.device.receive(discarded))
    {
    }
    syncDeviceState(now);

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
            pendingReadout_.label = parameter.label;
            pendingReadout_.value = parameter.value;
            hasPendingReadout_ = true;
        }
    }

    refreshLeds();
    renderFrame(now);
    sendNextMessage(now);
}
