/**
 * @file config_common.h
 * @brief Definitions shared by every board header.
 */
#pragma once

#include <stdint.h>

namespace config
{
/** @brief Pin value for hardware that is not fitted. */
constexpr uint8_t kNoPin = UINT8_MAX;
}  // namespace config
