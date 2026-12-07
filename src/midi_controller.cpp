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
                      static_cast<uint8_t>(ControlAction::LooperRecordOverdub) == 3,
              "Looper actions must be contiguous");
static_assert(static_cast<uint8_t>(ControlAction::ValueDisplay) -
                      static_cast<uint8_t>(ControlAction::ValueUp) == 3,
              "Value actions must be contiguous");
}  // namespace

MidiController::MidiController(const MidiControllerConfig& config)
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
      error_(ConfigError::None),
      lastSendResult_(MidiResult::Ok),
      lastDisplayResult_(DisplayResult::Ok)
{
}

ConfigError MidiController::begin()
{
    const ConfigError result = validateConfiguration();
    return result == ConfigError::None ? result : fail(result);
}

ConfigError MidiController::error() const
{
    return error_;
}

MidiResult MidiController::lastSendResult() const
{
    return lastSendResult_;
}

DisplayResult MidiController::lastDisplayResult() const
{
    return lastDisplayResult_;
}

ConfigError MidiController::fail(ConfigError code)
{
    error_ = code;
    config_.pixels.clear();
    config_.pixels.write();
    // The error is already latched; a display fault cannot be reported any further.
    config_.display.showError(static_cast<uint8_t>(code));
    return code;
}

ConfigError MidiController::validateConfiguration()
{
    ConfigError result = config_.midiMap.validate();
    if (result != ConfigError::None)
    {
        return result;
    }
    result = snap_.begin();
    if (result != ConfigError::None)
    {
        return result;
    }
    if (config_.controlCount > 0 && config_.controls == nullptr)
    {
        return ConfigError::InvalidAction;
    }
    for (size_t index = 0; index < config_.controlCount; ++index)
    {
        if (config_.controls[index] == nullptr)
        {
            return ConfigError::InvalidAction;
        }
    }
    if (config_.ledModeCount > NeoPixelManager::kMaximumSubsets ||
        (config_.ledModeCount > 0 && config_.ledModes == nullptr))
    {
        return ConfigError::LedMapSize;
    }
    // Setting a pattern fails for a subset that does not exist on the strip.
    const NeoPixelPattern off = NeoPixelPattern::off();
    for (size_t index = 0; index < config_.ledModeCount; ++index)
    {
        if (config_.pixels.setPattern(off, static_cast<NeoPixelManager::SubsetId>(index)) !=
            NeoPixelResult::Ok)
        {
            return ConfigError::LedMapSize;
        }
    }
    return validateActions();
}

bool MidiController::anyControlReports(ControlAction action) const
{
    for (size_t index = 0; index < config_.controlCount; ++index)
    {
        if (config_.controls[index]->reportsAction(action))
        {
            return true;
        }
    }
    return false;
}

bool MidiController::anyControlReportsRange(ControlAction first, ControlAction last) const
{
    for (uint8_t raw = static_cast<uint8_t>(first); raw <= static_cast<uint8_t>(last); ++raw)
    {
        if (anyControlReports(static_cast<ControlAction>(raw)))
        {
            return true;
        }
    }
    return false;
}

ConfigError MidiController::validateActions()
{
    const bool valueUsed = anyControlReportsRange(ControlAction::ValueUp, ControlAction::ValueDisplay);
    if (valueUsed && config_.valueParameterCount == 0)
    {
        return ConfigError::ValueUnconfigured;
    }
    if (config_.valueParameterCount > 0)
    {
        const ConfigError result = value_.begin();
        if (result != ConfigError::None)
        {
            return result;
        }
    }
    for (uint8_t raw = static_cast<uint8_t>(ControlAction::Stomp1);
         raw <= static_cast<uint8_t>(ControlAction::Stomp4); ++raw)
    {
        const ControlAction action = static_cast<ControlAction>(raw);
        if (anyControlReports(action) && !stomp_.isAssigned(action))
        {
            return ConfigError::StompUnconfigured;
        }
    }
    for (uint8_t raw = static_cast<uint8_t>(ControlAction::LooperRecordOverdub);
         raw <= static_cast<uint8_t>(ControlAction::LooperClear); ++raw)
    {
        const ControlAction action = static_cast<ControlAction>(raw);
        if (anyControlReports(action) && !looper_.isAssigned(action))
        {
            return ConfigError::LooperUnconfigured;
        }
    }
    return ConfigError::None;
}

bool MidiController::enqueue(const MidiMessage& message)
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

ConfigError MidiController::handleAction(ControlAction action)
{
    ConfigError result = ConfigError::None;
    bool queued = true;

    if (isSnapAction(action))
    {
        result = snap_.executeAction(action);
        queued = result != ConfigError::None || queueSnap();
    }
    else if (action == ControlAction::PresetUp || action == ControlAction::PresetDown)
    {
        result = preset_.executeAction(action);
        if (result == ConfigError::None)
        {
            queued = enqueue(preset_.message());
            snap_.reset();
            queued = queued && enqueue(snap_.message());
        }
    }
    else if (isLooperAction(action))
    {
        result = looper_.executeAction(action);
        queued = result != ConfigError::None || enqueue(looper_.message());
    }
    else if (isStompAction(action))
    {
        result = stomp_.executeAction(action);
        queued = result != ConfigError::None || enqueue(stomp_.message());
    }
    else if (isValueAction(action))
    {
        result = value_.executeAction(action);
        queued = result != ConfigError::None || enqueue(value_.message());
    }

    if (result != ConfigError::None)
    {
        return result;
    }
    return queued ? ConfigError::None : ConfigError::QueueOverflow;
}

const NeoPixelPattern* MidiController::patternFor(LedMode ledMode) const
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
        const NeoPixelPattern* pattern = patternFor(config_.ledModes[index]);
        if (pattern == nullptr || pattern == appliedPatterns_[index])
        {
            continue;
        }
        if (config_.pixels.setPattern(*pattern, static_cast<NeoPixelManager::SubsetId>(index)) ==
            NeoPixelResult::Ok)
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
            fail(ConfigError::QueueOverflow);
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
        lastSendResult_ = config_.output.send(queue_[queueHead_]);
        if (lastSendResult_ == MidiResult::TransmitBufferFull)
        {
            return;
        }
    }
    queueHead_ = (queueHead_ + 1) % kMessageQueueCapacity;
    --queueCount_;
}

void MidiController::update()
{
    if (error_ != ConfigError::None)
    {
        return;
    }
    const uint32_t now = millis();
    config_.output.update();
    syncOutputState(now);
    if (error_ != ConfigError::None)
    {
        return;
    }

    ValueReadout readout{};
    const ValueReadout* touchedValue = nullptr;
    for (size_t index = 0; index < config_.controlCount; ++index)
    {
        const ControlAction action = config_.controls[index]->update();
        if (action == ControlAction::None)
        {
            continue;
        }
        const ConfigError result = handleAction(action);
        if (result != ConfigError::None)
        {
            fail(result);
            return;
        }
        if (isValueAction(action))
        {
            const ValueParameter& parameter = value_.current();
            readout.label = parameter.label;
            readout.value = parameter.value;
            touchedValue = &readout;
        }
    }

    refreshLeds();
    lastDisplayResult_ = config_.display.refresh(preset_.value(), snap_.value(), touchedValue, now);
    config_.pixels.update();
    config_.pixels.write();
    sendNextMessage(now);
}
