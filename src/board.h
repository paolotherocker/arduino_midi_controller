/**
 * @file board.h
 * @brief Selects the board and validates its settings at compile time.
 *
 * Include exactly one board header below. Every board header defines the same names in
 * namespace board (see board_pico.h for the full list). Optional hardware is switched off
 * with kHasDisplay and kHasEncoder.
 */
#pragma once

#include "board_common.h"

// Select the board by changing this include.
#include "board_pico.h"

static_assert(board::kControlButtonCount > 0, "At least one control button is required");
static_assert(board::kStripCount > 0, "At least one strip is required");
static_assert(board::kStripCount <= NeoPixelManager::kMaximumSubsets,
              "More strips than NeoPixelManager subsets");
static_assert(board::kUpdateIntervalMilliseconds > 0, "Update interval must be positive");
static_assert(!board::kHasDisplay ||
                  (board::kDisplayClockPin != board::kNoPin &&
                   board::kDisplayDataPin != board::kNoPin &&
                   board::kDisplayClockPin != board::kDisplayDataPin),
              "A fitted display needs two distinct pins");
static_assert(!board::kHasEncoder ||
                  (board::kEncoderClockPin != board::kNoPin &&
                   board::kEncoderDataPin != board::kNoPin &&
                   board::kEncoderSwitchPin != board::kNoPin &&
                   board::kEncoderClockPin != board::kEncoderDataPin),
              "A fitted encoder needs clock, data and switch pins");
static_assert(!board::kHasEncoder || board::kValueParameterCount > 0,
              "A fitted encoder needs at least one value parameter");
