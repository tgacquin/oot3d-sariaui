// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <vector>
#include "common/atomic_shared_ptr.h"

namespace OOT3D::WorldMap { struct WarmPair; }
namespace OOT3D::WorldMap::Pack {
// Both sheets use the original 512x256 atlas coordinates. Keep the decoded
// originals for packs that supply only one of the sheets.
struct Sheet {
    std::array<std::uint64_t,2> hashes{};
    std::vector<std::uint8_t> rgba;
};
// The CPU cloud compositor samples top-down RGBA pixels. A worker prepares
// one immutable image per pack, independent of discovery or pause-menu state.
struct CloudImage {
    unsigned width{},height{};
    std::vector<std::array<std::uint8_t,4>> pixels;
};
struct CloudAtlas {
    std::array<std::uint64_t,2> hashes{};
    std::vector<std::uint32_t> native;
    Common::AtomicSharedPtr<const CloudImage> replacement;
};
inline Common::AtomicSharedPtr<const CloudAtlas> clouds;
struct Sheets {std::array<Sheet,2> sheet;};
inline Common::AtomicSharedPtr<const Sheets> sheets;
inline std::atomic<bool> active{},custom_paper{};
using Vec=std::array<float,4>;
struct Mask;
struct Draw {
    std::shared_ptr<const Mask> mask;
    Vec bounds{},map{},crop{},map_color{},paper_color{},fade{},fade_color{},paper_bounds{};
    bool dungeon{};
    std::array<Vec,6> papers{};
    unsigned address{},epoch{};
    std::uint64_t frame{};
};
inline Common::AtomicSharedPtr<const Draw> draw;
// RG stores the editable silhouette and its soft shadow in map coordinates,
// including the 48 native pixels outside the artwork. Independent of HD size.
struct Mask {
    static constexpr unsigned Width=416,Height=336,Padding=48;
    std::vector<std::uint8_t> rgba;
    // A map-only pack keeps the original stitched parchment exactly.
    std::vector<std::uint8_t> native_paper;
    Vec paper_bounds{};
    std::weak_ptr<const WarmPair> recipe;
};
inline Common::AtomicSharedPtr<const Mask> mask;
}
