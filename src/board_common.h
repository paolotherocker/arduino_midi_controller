/**
 * @file board_common.h
 * @brief Definitions shared by every board header.
 */
#pragma once

#include <stdint.h>

namespace board
{
/** @brief Pin value for hardware that is not fitted. */
constexpr uint8_t kNoPin = UINT8_MAX;
}  // namespace board
