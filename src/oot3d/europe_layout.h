// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <span>

namespace OOT3D::EuropeLayout {
// Relocate the two shifted text ranges to the addresses used by the presentation
// and randomizer hooks. Preserve regional resources and the five-language selector.
constexpr std::uint32_t Canonical(std::uint32_t pc) {
    if(pc>=0x419f10 && pc<0x4366b0)return pc-36;
    if(pc>=0x4366b0 && pc<0x4a5b00)return pc-32;
    return pc;
}
inline std::uint64_t Hash(std::span<const std::uint8_t> bytes) {
    std::uint64_t value=14695981039346656037ULL;
    for(auto byte:bytes)value=(value^byte)*1099511628211ULL;
    return value;
}
inline bool Align(std::span<std::uint8_t> code) {
    if(code.size()!=4567040 || Hash(code)!=0x69b148b467974bf4ULL)return false;
    constexpr std::uint32_t literals[]{
#include "oot3d/europe_layout_literals.inc"
    };
    auto next=std::begin(literals);
    constexpr unsigned base=0x100000;
    // Keep the cartridge's region selection and replace only its jump table
    // with the equivalent compact selection (CFG IDs 0..5 -> 2,2,4,3,8,6).
    constexpr std::uint32_t select[]{
        0xe3550002,0x13550003,0xe3a05002,0x1a000008, // foreign region -> English
        0xe3500002,0x03a05004,0xe3500003,0x03a05003,
        0xe3500004,0x03a05008,0xe3500005,0x03a05006,
    };
    for(unsigned pc=base;pc<base+code.size();pc+=4) {
        const unsigned source=pc>=0x419eec && pc<0x43668c?pc+36:
                              pc>=0x436690 && pc<0x4a5ae0?pc+32:pc;
        std::uint32_t word;
        std::memcpy(&word,code.data()+source-base,4);
        if(pc>=0x419ebc && pc<0x419eec)word=select[(pc-0x419ebc)/4];
        else if(pc==0x43668c || (pc>=0x4a5ae0 && pc<0x4a5b00))word=~0u;
        else if(next!=std::end(literals) && pc==*next)++next;
        else if(pc==0x2e5bb0 || pc==0x306990)word-=32; // PC-relative data offsets
        else if(pc==0x2fc3e0)word-=36;
        else if(pc==0x44d950 || pc==0x44d954)word+=32;
        else if(pc<0x4c9a00 && (word&0x0e000000)==0x0a000000) {
            const auto displacement=((word&0xffffffu)-(word&0x800000u)*2)*4;
            const auto target=Canonical(source+8+displacement);
            word=(word&0xff000000u)|(((target-pc-8)/4)&0xffffffu);
        } else word=Canonical(word);
        std::memcpy(code.data()+pc-base,&word,4);
    }
    return Hash(code)==0x937ec1b58432ab4fULL;
}
}
