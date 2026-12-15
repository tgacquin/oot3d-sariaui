// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <atomic>
#include <cstdint>

namespace OOT3D::RunAndRoll {
// Local to the running emulator. Never saved in either player's profile.
inline std::atomic<bool> enabled{false};

constexpr bool PressRoll(std::int64_t game_time_us) {
    // Hold A across multiple native 30 Hz updates, then release between rolls.
    return game_time_us % 1'200'000 < 100'000;
}
} // namespace OOT3D::RunAndRoll
