// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/hd_font.h"
namespace OOT3D::HDText {
// CityHash64 of the base ETC1A4 level of zelda_field_keep/tex/soft_number.ctxb.
inline constexpr std::uint64_t ArcheryScoreHash=0x808996257dae3b04ULL;
enum class NumberUse { Sheet, HUD, MediumAmmoDigits };
std::vector<std::uint8_t> ResizeForUpload(std::span<const std::uint8_t> rgba,
    unsigned native_width, unsigned native_height, float scale, bool overlay);
unsigned CandidateBytes(const HDFont::Descriptor& d);
unsigned SheetMask(const HDFont::Descriptor& d, std::uint64_t hash);
std::vector<std::uint8_t> RenderSheet(const HDFont::Descriptor& d, std::uint64_t hash,
    std::span<const std::uint8_t> tiled, unsigned selected, bool backdrop, NumberUse numbers, bool overlay = false);
}
