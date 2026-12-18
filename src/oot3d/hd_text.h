// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/hd_font.h"
namespace OOT3D::HDText {
// Profile masks use stable bit positions. Retired bits 3 (square digits) and 10 (save stones) stay unused.
enum Category { Standard, Prompts, Numbers, Map = 4, Area, Heading, Boss, GameOver, PauseLabels, DungeonFloors = 11, Count };
constexpr std::array labels{"Standard game text", "Action button prompts and numerals", "Counter numbers",
    "", "World map labels", "Area banner names", "Current Location heading",
    "Boss cards", "Game Over", "Pause page labels", "",
    "Dungeon floor numbers"};
constexpr std::array ids{"standard", "prompt", "num", "", "map", "area", "heading", "boss", "game", "tabs", "", "floors"};
constexpr std::array<int, Count> authored_border{0,15,13,0,15,17,0,18,25,19,0,16};
constexpr unsigned All = ((1u << Count) - 1) & ~((1u << 3) | (1u << 10));
inline std::atomic<bool> master{true}, prefer_pack{true}, dirty{false};
constexpr std::array Resolutions{1.f, 1.5f, 2.f, 3.f, 4.f};
constexpr int DefaultResolution = Resolutions.size() - 1;
inline int ResolutionIndex(float scale) {
    const auto found = std::find(Resolutions.begin(), Resolutions.end(), scale);
    return found == Resolutions.end() ? DefaultResolution : int(found - Resolutions.begin());
}
inline std::atomic<int> resolution_index{DefaultResolution};
inline std::atomic<unsigned> categories{All};
inline std::atomic<int> weight{HDFont::Thin};
inline std::array<std::atomic<int>,Count> borders{0,15,13,0,15,17,0,18,25,19,0,16};
inline std::atomic<std::uint64_t> revision{0};
inline bool MayReplace(bool custom_surface) {
    return master.load() && (!custom_surface || !prefer_pack.load());
}
inline bool Active(Category c) { return master.load() && (categories.load() & (1u << c)); }
inline void Apply() {
    HDFont::SetMode(Active(Standard) ? weight.load() : HDFont::Original);
    ++revision;
}
}
