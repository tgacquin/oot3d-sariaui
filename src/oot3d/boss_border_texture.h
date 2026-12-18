// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/interpolation_state.h"
#include <atomic>
#include <cstdint>

namespace OOT3D::BossBorder {
// Pair the generated border mask with the portrait submitted for this card.
// Both are guest linear allocations, sampled by their physical PICA addresses.
inline std::atomic<std::uint64_t> texture_pair{}, submission_frame{};
inline std::atomic<unsigned> submission_epoch{};
inline void BindPortrait(std::uint32_t border, std::uint32_t portrait) {
    constexpr std::uint32_t offset = 0x20000000 - 0x14000000;
    if (border < 0x14000000 || border > 0x1c000000-512*512*4 ||
        portrait < 0x14000000 || portrait > 0x1c000000-1024*256/2) {
        texture_pair.store(0);
        return;
    }
    submission_epoch.store(Interpolation::generation.load());
    submission_frame.store(Interpolation::guest_frames.load());
    texture_pair.store((std::uint64_t(border+offset)<<32) | (portrait+offset));
}
inline std::uint32_t PortraitFor(std::uint32_t border) {
    const auto pair=texture_pair.load();
    if ((pair>>32)!=border || !pair) return 0;
    const auto now=Interpolation::guest_frames.load(), frame=submission_frame.load();
    if (submission_epoch.load()!=Interpolation::generation.load() || now<frame || now-frame>2) return 0;
    return std::uint32_t(pair);
}
}
