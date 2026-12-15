// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstdint>
namespace OOT3D::Region {
constexpr std::uint64_t USA=0x0004000000033500ULL,Europe=0x0004000000033600ULL;
constexpr bool Supported(std::uint64_t title) {return title==USA || title==Europe;}
}
