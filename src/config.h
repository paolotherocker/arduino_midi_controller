/**
 * @file config.h
 * @brief Selects the board and validates its settings at compile time.
 *
 * Include exactly one board header below. Every board header defines the same names in
 * namespace config (see config_pico.h for the full list). Optional hardware is switched off
 * with kHasDisplay and kHasEncoder.
 */
#pragma once

#include "config_common.h"

// Select the board by changing this include.
#include "config_pico.h"

static_assert(config::kControlButtonCount > 0, "At least one control button is required");
static_assert(config::kStripCount > 0, "At least one strip is required");
static_assert(config::kStripCount <= NeoPixelManager::kMaximumSubsets,
              "More strips than NeoPixelManager subsets");
static_assert(config::kUpdateIntervalMilliseconds > 0, "Update interval must be positive");
static_assert(!config::kHasDisplay ||
                  (config::kDisplayClockPin != config::kNoPin &&
                   config::kDisplayDataPin != config::kNoPin &&
                   config::kDisplayClockPin != config::kDisplayDataPin),
              "A fitted display needs two distinct pins");
static_assert(!config::kHasEncoder ||
                  (config::kEncoderClockPin != config::kNoPin &&
                   config::kEncoderDataPin != config::kNoPin &&
                   config::kEncoderSwitchPin != config::kNoPin &&
                   config::kEncoderClockPin != config::kEncoderDataPin),
              "A fitted encoder needs clock, data and switch pins");
static_assert(!config::kHasEncoder || config::kValueParameterCount > 0,
              "A fitted encoder needs at least one value parameter");
