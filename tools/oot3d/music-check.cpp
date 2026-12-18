// SPDX-License-Identifier: GPL-2.0-or-later
#include "oot3d/music.h"
#include "oot3d/menu_sounds.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>
using namespace OOT3D;
using namespace OOT3D::Music;
struct Memory {
    std::map<U32,U32> words;
    std::optional<U32> Read(U32 at) {
        const auto i=words.find(at);return i==words.end()?std::nullopt:std::optional<U32>{i->second};
    }
    void Write(U32 at,U32 word) {words.at(at)=word;}
};
int main(int argc,char** argv) {
    assert(!AudioSettings::short_menu_sounds);
    for(bool ready:{false,true}) {
        AudioSettings::short_menu_cues_ready=ready;
        for(U32 caller:{0x42eecc,0x42efb0,0x42f094})
            assert(WindowCue(OpenSVC,caller)==(ready?AudioSettings::ShortOpen:0x01000485));
        for(U32 caller:{0x4249a4,0x43893c,0x433d64,0x2ec938,0x42d260,0x42d4a0,0x42d50c,0x442f3c})
            assert(WindowCue(CloseSVC,caller)==(ready?AudioSettings::ShortClose:0x01000486));
        assert(WindowCue(OpenSVC,0x42edc4)==0x01000485); // Save before activation
        assert(WindowCue(OpenSVC,0x42f264)==0x01000485);
        for(U32 caller:{0x439874,0x43aaf0,0x43ac4c,0x43ac70})
            assert(WindowCue(CloseSVC,caller)==0x01000486);
    }
    if(argc>2) {
        std::ifstream file(argv[2],std::ios::binary);assert(file);
        const std::vector<std::uint8_t> bank(std::istreambuf_iterator<char>(file),{});
        MenuSounds::Cues cues{};
        assert(MenuSounds::Locate(bank,cues));
        auto edited=bank;
        assert(MenuSounds::Shorten(edited));
        using Messages::Read32;
        assert(edited[cues.spare_open+8]==bank[cues.open+8]);
        assert(edited[cues.spare_close+8]==bank[cues.close+8]);
        const auto files=Read32(edited,0x30);
        const auto dest=files+8+Read32(edited,cues.file+16);
        assert(dest>=bank.size() && dest%32==0 && Read32(edited,12)==edited.size());
        assert(files+Read32(edited,0x34)==edited.size() && files+Read32(edited,files+4)==edited.size());
        assert(dest+Read32(edited,cues.file+20)==edited.size());
        assert(dest+Read32(edited,dest+12)==edited.size());
        const auto labels=dest+Read32(edited,dest+0x24);
        assert(labels==dest+0x40+Read32(edited,dest+0x1c));
        assert(labels==dest+0x40+Read32(edited,dest+0x44));
        // All native tracks, jump targets and labels survive byte-for-byte.
        assert(std::equal(edited.begin()+dest+0x48,edited.begin()+dest+0xac0,bank.begin()+cues.data));
        assert(std::equal(edited.begin()+labels,edited.end(),bank.begin()+cues.data+0xa78));
        const auto open=Read32(edited,cues.spare_open+84),close=Read32(edited,cues.spare_close+84);
        const auto seq=std::span(edited).subspan(dest+0x48,labels-dest-0x48);
        struct Track {unsigned jump, size; std::uint64_t hash;};
        const Track tracks[]={{open+5,28,0x04f303c9f25e8ff7ULL},{open,25,0x7b1be70370a118a0ULL},
                              {close+5,28,0xd73f235086f0235fULL},{close,29,0x7ec1f3bb3832a11cULL}};
        for(const auto& t:tracks) {
            assert(seq[t.jump]==0x88 || seq[t.jump]==0x89);
            const auto ptr=t.jump+(seq[t.jump]==0x88?2:1);
            const unsigned at=(seq[ptr]<<16)|(seq[ptr+1]<<8)|seq[ptr+2];
            assert(at>=0xa78 && at+t.size<=seq.size() && seq[at+t.size-1]==0xff);
            if(t.jump>=close) {
                // Only two-byte setup commands may precede the first note.
                unsigned pos=at;
                while(pos<at+t.size && seq[pos]>0x80)pos+=2;
                assert(pos<at+t.size && seq[pos]<0x80);
            }
            const auto native_peak=bank[cues.data+(t.jump>=close?0x9d:0x47)+1];
            if(t.jump==open+5 || t.jump==close+5) {
                assert(seq[at+19]==native_peak && seq[at+22]<=native_peak && seq[at+25]==native_peak);
            } else {
                assert(seq[at+t.size-3]<native_peak && seq[at+(t.jump==open?19:21)]<=native_peak);
            }
            assert(Messages::Fingerprint(seq.subspan(at,t.size))==t.hash);
        }
        auto restored=edited;
        restored.resize(bank.size());
        for(std::size_t at:{std::size_t(12),std::size_t(0x34),std::size_t(files+4),cues.file+16,cues.file+20})
            Messages::Write32(restored,at,Read32(bank,at));
        std::copy_n(bank.begin()+cues.spare_open,216,restored.begin()+cues.spare_open);
        assert(restored==bank);
        for(auto pos:{cues.open+8,cues.close+8,cues.data+0xa5,cues.spare_close+8,std::size_t(0x24)}) {
            auto modified=bank;
            modified[pos]^=1;
            const auto before=modified;
            assert(!MenuSounds::Shorten(modified) && before==modified);
        }
        restored.resize(cues.data+0x50);assert(!MenuSounds::Shorten(restored));
        assert(!MenuSounds::Shorten(edited));
        std::cout<<"MM3D menu tracks, cue volumes, archive isolation and fallback passed\n";
    }
    Memory m;
    if(argc>1) {
        std::ifstream file(argv[1],std::ios::binary);assert(file);U32 word;
        for(U32 at=0x100000;file.read(reinterpret_cast<char*>(&word),4);at+=4)m.words[at]=word;
        assert(CodeMatches(m));
        constexpr std::pair<U32,U32> direct_open_loads[]{
            {0x32c590,0x32c5d4},{0x4248f8,0x424bdc},{0x433cb8,0x4341a4},{0x42d420,0x42d664}};
        for(const auto& [pc,literal]:direct_open_loads) {
            assert(CodeMatches(m,pc));
            m.words[literal]^=1;assert(!CodeMatches(m,pc));m.words[literal]^=1;
        }
        assert(Instruction(0x2fd874,*m.Read(0x2fd874))==(0xef000000|OpenSVC));
        assert(Instruction(0x2fd8ac,*m.Read(0x2fd8ac))==(0xef000000|CloseSVC));
        assert(Instruction(PC,Word)==(0xef000000|SVC));
        m.words[0x30ceec]^=1;assert(!CodeMatches(m));
        assert(Instruction(PC,Word^1)==(Word^1));
        m.words.clear();
    }
    constexpr U32 sound=0x8000000,command=0x8010000;
    constexpr U32 gain=std::bit_cast<U32>(.37f);
    m.words={{sound,SequenceVTable},{sound+0x9c,0x010005c4},
             {sound+0xb0,0x3f000000},{command+0x14,0},{command+0x18,0x3f800000}};
    for(U32 id:{0x01000585u,0x01000588u,0x0100058cu,0x010005c4u,0x010005dau,0x010005efu}) {
        m.words[sound+0x9c]=id;const auto before=m.words;
        AudioSettings::mute_music=false;Store(m,sound,command,gain);
        assert(m.words.at(command+0x14)==gain);
        AudioSettings::mute_music=true;Store(m,sound,command,gain);
        assert(m.words.at(command+0x14)==0);
        AudioSettings::mute_music=false;Store(m,sound,command,gain);
        assert(m.words.at(command+0x14)==gain);
        for(auto [at,value]:before)if(at!=command+0x14)assert(m.words.at(at)==value);
    }
    AudioSettings::mute_music=true;
    for(U32 id:{0x01000498u,0x01000575u,0x01000590u,0x01000593u,0x010005a0u,
               0x010005b1u,0x010005b6u,0x010005aeu,0x010005c0u,0xffffffffu}) {
        m.words[sound+0x9c]=id;Store(m,sound,command,gain);
        assert(m.words.at(command+0x14)==gain);
    }
    m.words[sound+0x9c]=0x01000000;
    Store(m,sound,command,gain);assert(m.words.at(command+0x14)==gain);
    m.words[sound]=StreamVTable;
    Store(m,sound,command,gain);assert(m.words.at(command+0x14)==0);
    m.words[sound]=0x4eca20; // WaveSound: overlapping IDs must not silence effects.
    m.words[sound+0x9c]=0x010005c4;
    Store(m,sound,command,gain);assert(m.words.at(command+0x14)==gain);
    assert(!IsMusicSound(m,0));assert(!IsMusicSound(m,sound+1));
    AudioSettings::mute_music=false;
    std::cout<<"Native music gain signature, BGM/Field/credits classification, preserved songs/effects and live unmute passed\n";
}
