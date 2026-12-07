/**
 * @file managers.cpp
 * @brief Implementation of the state managers.
 */
#include "managers.h"

namespace
{
constexpr uint32_t kFastStepMilliseconds = 40;
constexpr uint8_t kFastStepMultiplier = 4;
constexpr uint32_t kMediumStepMilliseconds = 80;
constexpr uint8_t kMediumStepMultiplier = 2;
constexpr uint8_t kMaximumDataValue = midi_limits::kMaximumDataValue;
constexpr uint8_t kSnapGroupSize = 2;

static_assert(static_cast<uint8_t>(ControlAction::Snap7And8) -
                      static_cast<uint8_t>(ControlAction::Snap1And2) ==
                  manager_limits::kSnapGroupCount - 1,
              "Snap group actions must be contiguous");
static_assert(static_cast<uint8_t>(LedMode::Snap7And8) - static_cast<uint8_t>(LedMode::Snap1And2) ==
                  manager_limits::kSnapGroupCount - 1,
              "Snap group LED modes must be contiguous");
static_assert(static_cast<uint8_t>(ControlAction::Stomp4) -
                      static_cast<uint8_t>(ControlAction::Stomp1) ==
                  manager_limits::kStompCount - 1,
              "Stomp actions must be contiguous");
static_assert(static_cast<uint8_t>(LedMode::Stomp4) - static_cast<uint8_t>(LedMode::Stomp1) ==
                  manager_limits::kStompCount - 1,
              "Stomp LED modes must be contiguous");

const NeoPixelPattern kOffPattern = NeoPixelPattern::off();

bool indexFromRange(uint8_t value, uint8_t first, size_t count, size_t& index)
{
    if (value < first || value >= first + count)
    {
        return false;
    }
    index = static_cast<size_t>(value - first);
    return true;
}

bool snapGroupFromAction(ControlAction action, size_t& group)
{
    return indexFromRange(static_cast<uint8_t>(action), static_cast<uint8_t>(ControlAction::Snap1And2),
                          manager_limits::kSnapGroupCount, group);
}

bool snapGroupFromLedMode(LedMode ledMode, size_t& group)
{
    return indexFromRange(static_cast<uint8_t>(ledMode), static_cast<uint8_t>(LedMode::Snap1And2),
                          manager_limits::kSnapGroupCount, group);
}

bool stompFromAction(ControlAction action, size_t& index)
{
    return indexFromRange(static_cast<uint8_t>(action), static_cast<uint8_t>(ControlAction::Stomp1),
                          manager_limits::kStompCount, index);
}

bool stompFromLedMode(LedMode ledMode, size_t& index)
{
    return indexFromRange(static_cast<uint8_t>(ledMode), static_cast<uint8_t>(LedMode::Stomp1),
                          manager_limits::kStompCount, index);
}

uint8_t clampValue(int16_t value, uint8_t minimum, uint8_t maximum)
{
    if (value < minimum)
    {
        return minimum;
    }
    if (value > maximum)
    {
        return maximum;
    }
    return static_cast<uint8_t>(value);
}
}  // namespace

// SnapManager

SnapManager::SnapManager(const MidiMap& midiMap, const PatternMap& patternMap, uint8_t defaultSnap)
    : midiMap_(midiMap),
      patternMap_(patternMap),
      defaultSnap_(defaultSnap),
      defaultValid_(defaultSnap >= 1 && defaultSnap <= manager_limits::kSnapCount),
      secondary_{},
      activeGroup_(0),
      value_(1)
{
    if (!defaultValid_)
    {
        defaultSnap_ = 1;
    }
    reset();
}

ConfigError SnapManager::begin()
{
    return defaultValid_ ? ConfigError::None : ConfigError::SnapDefault;
}

void SnapManager::reset()
{
    for (size_t group = 0; group < manager_limits::kSnapGroupCount; ++group)
    {
        secondary_[group] = false;
    }
    activeGroup_ = static_cast<size_t>((defaultSnap_ - 1) / kSnapGroupSize);
    secondary_[activeGroup_] = (defaultSnap_ % kSnapGroupSize) == 0;
    value_ = defaultSnap_;
}

ConfigError SnapManager::executeAction(ControlAction action)
{
    size_t group = 0;
    if (!snapGroupFromAction(action, group))
    {
        return ConfigError::InvalidAction;
    }

    bool secondary = secondary_[group];
    if (activeGroup_ == group)
    {
        secondary = !secondary;
    }
    activeGroup_ = group;
    secondary_[group] = secondary;
    value_ = static_cast<uint8_t>(group * kSnapGroupSize + 1 + (secondary ? 1 : 0));
    return ConfigError::None;
}

const MidiMessage& SnapManager::snapModeMessage() const
{
    return midiMap_.snapMode;
}

const MidiMessage& SnapManager::message() const
{
    return midiMap_.snap[value_ - 1];
}

uint8_t SnapManager::value() const
{
    return value_;
}

const NeoPixelPattern& SnapManager::pattern(LedMode ledMode) const
{
    size_t group = 0;
    if (!snapGroupFromLedMode(ledMode, group))
    {
        return kOffPattern;
    }
    if (group == activeGroup_)
    {
        return patternMap_.snapActive[value_ - 1];
    }
    return patternMap_.snapPassive;
}

// PresetManager

PresetManager::PresetManager(const MidiMap& midiMap, uint8_t presetCount, uint8_t initial)
    : midiMap_(midiMap),
      presetCount_(presetCount < 1 ? 1 : presetCount),
      value_(1),
      message_(&midiMap.presetUp)
{
    value_ = clampValue(initial, 1, presetCount_);
}

const MidiMessage& PresetManager::presetModeMessage() const
{
    return midiMap_.presetMode;
}

ConfigError PresetManager::executeAction(ControlAction action)
{
    if (action == ControlAction::PresetUp)
    {
        message_ = &midiMap_.presetUp;
        value_ = (value_ >= presetCount_) ? 1 : static_cast<uint8_t>(value_ + 1);
    }
    else if (action == ControlAction::PresetDown)
    {
        message_ = &midiMap_.presetDown;
        value_ = (value_ <= 1) ? presetCount_ : static_cast<uint8_t>(value_ - 1);
    }
    else
    {
        return ConfigError::InvalidAction;
    }
    return ConfigError::None;
}

const MidiMessage& PresetManager::message() const
{
    return *message_;
}

uint8_t PresetManager::value() const
{
    return value_;
}

// LooperManager

LooperManager::LooperManager(const MidiMap& midiMap, const PatternMap& patternMap)
    : midiMap_(midiMap),
      patternMap_(patternMap),
      state_(LooperState::Empty),
      message_(&midiMap.looperUndo)
{
}

const MidiMessage* LooperManager::messageFor(ControlAction action) const
{
    switch (action)
    {
    case ControlAction::LooperRecordOverdub:
        return &midiMap_.looperRecordOverdub;
    case ControlAction::LooperStopPlay:
        return &midiMap_.looperStopPlay;
    case ControlAction::LooperClear:
        return &midiMap_.looperClear;
    case ControlAction::LooperUndo:
        return &midiMap_.looperUndo;
    default:
        return nullptr;
    }
}

bool LooperManager::isAssigned(ControlAction action) const
{
    const MidiMessage* message = messageFor(action);
    return message != nullptr && isMessageAssigned(*message);
}

ConfigError LooperManager::executeAction(ControlAction action)
{
    const MidiMessage* message = messageFor(action);
    if (message == nullptr)
    {
        return ConfigError::InvalidAction;
    }
    if (!isMessageAssigned(*message))
    {
        return ConfigError::LooperUnconfigured;
    }

    switch (action)
    {
    case ControlAction::LooperRecordOverdub:
        switch (state_)
        {
        case LooperState::Empty:
        case LooperState::Stopped:
            state_ = LooperState::Recording;
            break;
        case LooperState::Recording:
            state_ = LooperState::Playing;
            break;
        case LooperState::Playing:
            state_ = LooperState::Overdubbing;
            break;
        case LooperState::Overdubbing:
            state_ = LooperState::Playing;
            break;
        }
        break;
    case ControlAction::LooperStopPlay:
        if (state_ == LooperState::Stopped)
        {
            state_ = LooperState::Playing;
        }
        else if (state_ != LooperState::Empty)
        {
            state_ = LooperState::Stopped;
        }
        break;
    case ControlAction::LooperClear:
        state_ = LooperState::Empty;
        break;
    default:  // LooperUndo does not change the transport state.
        break;
    }
    message_ = message;
    return ConfigError::None;
}

const MidiMessage& LooperManager::message() const
{
    return *message_;
}

LooperState LooperManager::state() const
{
    return state_;
}

const NeoPixelPattern& LooperManager::pattern() const
{
    switch (state_)
    {
    case LooperState::Recording:
        return patternMap_.looperRecording;
    case LooperState::Playing:
        return patternMap_.looperPlaying;
    case LooperState::Overdubbing:
        return patternMap_.looperOverdubbing;
    case LooperState::Stopped:
        return patternMap_.looperStopped;
    case LooperState::Empty:
    default:
        return patternMap_.looperEmpty;
    }
}

// StompManager

StompManager::StompManager(const MidiMap& midiMap, const PatternMap& patternMap)
    : midiMap_(midiMap), patternMap_(patternMap), states_{}, lastIndex_(0)
{
}

bool StompManager::isAssigned(ControlAction action) const
{
    size_t index = 0;
    return stompFromAction(action, index) && isMessageAssigned(midiMap_.stompOn[index]);
}

bool StompManager::isOn(ControlAction action) const
{
    size_t index = 0;
    return stompFromAction(action, index) && states_[index];
}

ConfigError StompManager::executeAction(ControlAction action)
{
    size_t index = 0;
    if (!stompFromAction(action, index))
    {
        return ConfigError::InvalidAction;
    }
    if (!isMessageAssigned(midiMap_.stompOn[index]))
    {
        return ConfigError::StompUnconfigured;
    }
    states_[index] = !states_[index];
    lastIndex_ = index;
    return ConfigError::None;
}

const MidiMessage& StompManager::message() const
{
    return states_[lastIndex_] ? midiMap_.stompOn[lastIndex_] : midiMap_.stompOff[lastIndex_];
}

const NeoPixelPattern& StompManager::pattern(LedMode ledMode) const
{
    size_t index = 0;
    if (stompFromLedMode(ledMode, index) && states_[index])
    {
        return patternMap_.stompOn[index];
    }
    return kOffPattern;
}

// ValueManager

ValueManager::ValueManager(const MidiMap& midiMap, ValueParameter* parameters, size_t parameterCount)
    : midiMap_(midiMap),
      parameters_(parameters),
      parameterCount_(parameterCount),
      index_(0),
      ready_(false),
      hasStepped_(false),
      lastStepMilliseconds_(0)
{
}

ConfigError ValueManager::begin()
{
    ready_ = false;
    if (parameters_ == nullptr || parameterCount_ == 0)
    {
        return ConfigError::ValueUnconfigured;
    }
    for (size_t index = 0; index < parameterCount_; ++index)
    {
        const ValueParameter& parameter = parameters_[index];
        const bool channelValid = parameter.channel == ValueParameter::kDefaultChannel ||
                                  parameter.channel <= midi_limits::kMaximumChannel;
        const bool rangeValid = parameter.controller <= kMaximumDataValue &&
                                parameter.maximumValue <= kMaximumDataValue &&
                                parameter.minimumValue <= parameter.maximumValue &&
                                parameter.value >= parameter.minimumValue &&
                                parameter.value <= parameter.maximumValue && parameter.step >= 1;
        if (!channelValid || !rangeValid)
        {
            return ConfigError::ValueRange;
        }
    }
    index_ = 0;
    ready_ = true;
    return ConfigError::None;
}

ConfigError ValueManager::executeAction(ControlAction action)
{
    if (!ready_)
    {
        return ConfigError::ValueUnconfigured;
    }

    switch (action)
    {
    case ControlAction::ValueDisplay:
        return ConfigError::None;
    case ControlAction::ValueToggle:
        index_ = (index_ + 1) % parameterCount_;
        return ConfigError::None;
    case ControlAction::ValueUp:
    case ControlAction::ValueDown:
        break;
    default:
        return ConfigError::InvalidAction;
    }

    ValueParameter& parameter = parameters_[index_];
    const uint32_t now = millis();
    uint8_t multiplier = 1;
    if (hasStepped_)
    {
        const uint32_t interval = now - lastStepMilliseconds_;
        if (interval < kFastStepMilliseconds)
        {
            multiplier = kFastStepMultiplier;
        }
        else if (interval < kMediumStepMilliseconds)
        {
            multiplier = kMediumStepMultiplier;
        }
    }
    hasStepped_ = true;
    lastStepMilliseconds_ = now;

    int16_t delta = static_cast<int16_t>(parameter.step) * multiplier;
    if (action == ControlAction::ValueDown)
    {
        delta = -delta;
    }
    parameter.value = clampValue(static_cast<int16_t>(parameter.value + delta), parameter.minimumValue,
                                 parameter.maximumValue);
    return ConfigError::None;
}

const ValueParameter& ValueManager::current() const
{
    return parameters_[index_];
}

MidiMessage ValueManager::message() const
{
    if (!ready_)
    {
        return MidiMessage();
    }
    const ValueParameter& parameter = parameters_[index_];
    const uint8_t channel =
        parameter.channel == ValueParameter::kDefaultChannel ? midiMap_.channel : parameter.channel;
    return MidiMessage(MidiMessageType::ControlChange, channel, parameter.controller, parameter.value);
}
