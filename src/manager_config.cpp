/**
 * @file manager_config.cpp
 * @brief Implementation of MidiMap validation and PatternMap defaults.
 */
#include "manager_config.h"

namespace
{
bool isUnassigned(const MidiMessage& message)
{
    return message.status() == MidiResult::InvalidMessage;
}

bool isValidOptional(const MidiMessage& message)
{
    return message.isValid() || isUnassigned(message);
}
}  // namespace

ConfigError MidiMap::validate() const
{
    if (channel > midi_limits::kMaximumChannel)
    {
        return ConfigError::ValueRange;
    }

    bool requiredValid = snapMode.isValid() && presetUp.isValid() && presetDown.isValid() &&
                         presetMode.isValid();
    for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
    {
        requiredValid = requiredValid && snap[index].isValid();
    }

    bool optionalValid = isValidOptional(looperRecordOverdub) && isValidOptional(looperStopPlay) &&
                         isValidOptional(looperUndo) && isValidOptional(looperClear);
    for (size_t index = 0; index < manager_limits::kStompCount; ++index)
    {
        optionalValid = optionalValid && isValidOptional(stompOn[index]) &&
                        isValidOptional(stompOff[index]);
    }

    if (!requiredValid || !optionalValid)
    {
        return ConfigError::InvalidMessage;
    }

    for (size_t index = 0; index < manager_limits::kStompCount; ++index)
    {
        if (stompOn[index].isValid() != stompOff[index].isValid())
        {
            return ConfigError::StompUnconfigured;
        }
    }
    return ConfigError::None;
}

PatternMap::PatternMap()
    : snapPassive(NeoPixelPattern::off()),
      looperEmpty(NeoPixelPattern::off()),
      looperRecording(NeoPixelPattern::off()),
      looperPlaying(NeoPixelPattern::off()),
      looperOverdubbing(NeoPixelPattern::off()),
      looperStopped(NeoPixelPattern::off())
{
    for (size_t index = 0; index < manager_limits::kSnapCount; ++index)
    {
        snapActive[index] = NeoPixelPattern::off();
    }
    for (size_t index = 0; index < manager_limits::kStompCount; ++index)
    {
        stompOn[index] = NeoPixelPattern::off();
    }
}
