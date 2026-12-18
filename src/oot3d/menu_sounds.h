// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <array>
#include "oot3d/audio_settings.h"
#include "oot3d/message_patch.h"

namespace OOT3D::MenuSounds {
// Locate QueenSound's WIN_OPEN / WIN_CLOSE entries and their shared system
// sequence. All offsets in CSAR reference tables are relative to their table.
struct Cues {
    std::size_t open, close, data, file, spare_open, spare_close;
};
inline bool Locate(std::span<const std::uint8_t> archive, Cues& cues) {
    using Messages::Read32;
    if (archive.size()<0x40 || archive.size()>8*1024*1024) return false;
    const std::string_view bytes(reinterpret_cast<const char*>(archive.data()),archive.size());
    if (!bytes.starts_with("CSAR")) return false;
    const std::size_t info=Read32(archive,0x24), files=Read32(archive,0x30);
    if (info>bytes.size()-0x40 || files>bytes.size()-8 ||
        bytes.substr(info,4)!="INFO" || bytes.substr(files,4)!="FILE") return false;
    const auto entry=[&](unsigned section,unsigned index,std::size_t length)->std::size_t {
        const auto table_offset=Read32(archive,info+12+8*section);
        if (table_offset>bytes.size()-info-8) return 0;
        const auto table=info+8+table_offset;
        if (bytes.size()-table<12+8*index || Read32(archive,table)<=index)
            return 0;
        const auto offset=Read32(archive,table+8+8*index);
        if (offset>bytes.size()-table || length>bytes.size()-table-offset) return 0;
        return table+offset;
    };
    const auto open=entry(0,0x485,100), close=entry(0,0x486,100), file=entry(6,5,24);
    if (!open || !close || !file ||
        Messages::Fingerprint(archive.subspan(open,100))!=0x35b1f06a8baac151ULL ||
        Messages::Fingerprint(archive.subspan(close,100))!=0xff1258f84ff63da0ULL) return false;
    const auto offset=Read32(archive,file+16);
    if (offset>bytes.size()-files-8) return false;
    const auto seq=files+8+offset;
    constexpr std::size_t header=0x48, start=0x2d, end=0xd4;
    if (bytes.size()-seq<header+end || Read32(archive,file+20)<header+end ||
        bytes.substr(seq,4)!="CSEQ" || bytes.substr(seq+header-8,4)!="DATA" ||
        Messages::Fingerprint(archive.subspan(seq+header+start,end-start))!=0x53f5ee41487ceaebULL)
        return false;
    // Reserve SY_YOBI16/17, two unused aliases of the file cursor. Verify
    // the entire sequence (including label references) before relocating it.
    const auto spare=entry(0,AudioSettings::ShortOpen&0xffff,216);
    const auto other=entry(0,AudioSettings::ShortClose&0xffff,100);
    if (!spare || other!=spare+108 || Read32(archive,12)!=archive.size() ||
        Read32(archive,0x34)!=bytes.size()-files || Read32(archive,files+4)!=bytes.size()-files ||
        Read32(archive,file+20)!=0x1600 || bytes.size()-seq<0x1600 ||
        Messages::Fingerprint(archive.subspan(seq,0x1600))!=0x191aa8d53f6550baULL ||
        Messages::Fingerprint(archive.subspan(spare,216))!=0xa7ebad3777996040ULL)return false;
    cues={open,close,seq+header,file,spare,other};
    return true;
}

inline bool Shorten(std::vector<std::uint8_t>& archive) {
    Cues cues{};
    if (!Locate(archive,cues)) return false;
    using Messages::Read32;
    using Messages::Write32;
    // Append the expanded system CSEQ to FILE. Keep every other file at
    // its original offset, and preserve all native tracks and labels.
    constexpr unsigned header=0x48, labels=0xac0, extra=0xe0, size=0x1600;
    const auto source=cues.data-header;
    const auto files=Read32(archive,0x30);
    const auto dest=(archive.size()+31)&~std::size_t(31);
    archive.resize(dest+size+extra);
    const auto copyBytes=[&](std::size_t from,std::size_t to,std::size_t n) {
        std::copy_n(archive.begin()+from,n,archive.begin()+to);
    };
    copyBytes(source,dest,labels);
    copyBytes(source+labels,dest+labels+extra,size-labels);
    Write32(archive,12,archive.size());
    Write32(archive,0x34,archive.size()-files);
    Write32(archive,files+4,archive.size()-files);
    Write32(archive,cues.file+16,dest-files-8);
    Write32(archive,cues.file+20,size+extra);
    Write32(archive,dest+12,size+extra);
    Write32(archive,dest+0x1c,labels+extra-0x40);
    Write32(archive,dest+0x24,labels+extra);
    Write32(archive,dest+0x44,labels+extra-0x40);

    // Use the same relative track layout for the shorter pair. The original
    // WIN_OPEN / WIN_CLOSE entries still point to their full-length tracks.
    const auto native=std::span(archive).subspan(cues.data,0xd4);
    auto seq=std::span(archive).subspan(dest+labels,extra);
    std::copy(native.begin(),native.end(),seq.begin());
    constexpr unsigned base=labels-header;
    constexpr std::uint8_t rest=0x80, end=0xff;
    for (bool closing : {false,true}) {
        const unsigned lead=closing?0x8b:0x37, backing=closing?0xad:0x57;
        const unsigned notes=closing?0x9d:0x47;
        const unsigned start=closing?0x81:0x2d;
        const auto slot=closing?cues.spare_close:cues.spare_open;
        const auto original=closing?cues.close:cues.open;
        copyBytes(original+28,slot+28,72); // Retain the spare's string ID.
        archive[slot+8]=archive[original+8];
        Write32(archive,slot+84,base+start);
        // CSEQ track destinations are big-endian 24-bit offsets from DATA.
        const auto jump=[&](unsigned at,unsigned target) {
            seq[at]=(base+target)>>16;
            seq[at+1]=(base+target)>>8;
            seq[at+2]=(base+target)&255;
        };
        jump(start+2,backing);
        jump(start+6,lead);
        auto out=seq.begin()+lead;
        const auto copy=[&](unsigned at,unsigned size) {
            out=std::copy_n(native.begin()+at,size,out);
        };
        const auto note=[&](unsigned at,std::uint8_t velocity,std::uint8_t ticks) {
            // Match OoT's note velocity at the short arrangement's peak (93),
            // preserving the quieter backing notes and the open/close balance.
            *out++=native[at];
            *out++=static_cast<std::uint8_t>((native[at+1]*velocity+46)/93);
            *out++=ticks;
        };
        const auto delay=[&](std::uint8_t ticks) { *out++=rest; *out++=ticks; };

        // Start both closing voices on the exit cue. Omit MM3D's initial
        // 12-tick rests but keep the pause between the two backing notes.
        if (closing) {
            copy(0x95,2); // program
            copy(lead,5);
            *out++=80;  // decay
            copy(lead+6,1);
            *out++=100; // sustain
            copy(lead+8,1);
            *out++=110; // release before the native override
            copy(0x97,4);
            copy(0x9b,2); // pan
        } else {
            copy(lead,8);
            copy(0x6d,2); // initial release
            copy(0x3f,8);
        }
        // Ascend via the second note on open, descend via the third on close.
        note(notes,93,7);
        note(notes+(closing?6:3),closing?90:93,7);
        note(notes+12,93,24);
        *out=end;

        out=seq.begin()+backing;
        copy(closing?0xb7:0x61,13); // program, transpose and envelope through release command
        *out++=closing?110:122;
        if (closing) copy(0xc5,2); // opening accompaniment stays centered
        copy(0x71,3);
        *out++=closing?8:0; // portamento time
        note(backing+30,closing?93:90,closing?7:14);
        if (closing) delay(7);
        note(backing+35,closing?73:70,closing?12:24);
        *out=end;
    }
    return true;
}
}
