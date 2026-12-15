// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <atomic>
#include <cstdint>

namespace OOT3D::MagicMeter {
// OoT3D USA Rev 1 save.magicState. Magic_Update flashes during drain
// and all three held flash states. Reset (5) restores the steady border.
inline constexpr bool BorderFlashes(unsigned state, bool lens_active) {
    switch (state) {
    case 2: // Consume
    case 3: // Meter flash after consumption (includes a nocked elemental arrow)
    case 4: // Preview a pending cost (includes charging a magic spin attack)
    case 6: // Hold a pending cost without preview
        return true;
    case 7:
        return lens_active;
    default:
        return false;
    }
}

inline std::atomic<std::int64_t> border_elapsed_us{-1};

struct BorderPulse {
    std::int64_t start = -1, last = -1;
    unsigned generation{};

    std::int64_t Sample(bool active, std::int64_t now, unsigned epoch) {
        if (!active) start = -1;
        else if (start < 0 || now < last || epoch != generation) start = now;
        last = now;
        generation = epoch;
        return start < 0 ? -1 : now - start;
    }
};

// OoT's Magic_Update targets gray, gray, white, white. At 20 Hz
// YREG(40..43) give two ticks to change color and one tick to hold each end.
inline float BorderBrightness(std::int64_t elapsed) {
    constexpr float gray = 150.f / 255.f;
    const auto phase = std::max<std::int64_t>(0, elapsed) % 300000;
    if (phase < 100000) return 1.f - (1.f-gray) * (float(phase)/100000.f);
    if (phase < 150000) return gray;
    if (phase < 250000) return gray + (1.f-gray) * (float(phase-150000)/100000.f);
    return 1.f;
}
} // namespace OOT3D::MagicMeter
