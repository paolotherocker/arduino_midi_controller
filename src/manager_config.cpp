/**
 * @file manager_config.cpp
 * @brief Implementation of PatternMap defaults.
 */
#include "manager_config.h"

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
