// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/title_hooks.h"
#include <mutex>

namespace OOT3D::Randomizer::ItemTracker {
enum Section { Inventory,Equipment,Misc,Rewards,Songs,Dungeons,SectionCount };
inline constexpr std::array SectionNames{"Inventory","Equipment","Miscellaneous","Dungeon rewards","Songs","Dungeon items"};
inline std::array<std::atomic<int>,SectionCount> sections{1,1,1,1,1,0}; // Hidden, main, separate.
inline std::atomic<bool> enabled{},dirty{};
inline std::atomic<int> size{36},spacing{12},ammo_mode{1};
struct Snapshot {
    std::array<unsigned,24> items{};
    std::array<unsigned,15> ammo{};
    std::array<unsigned,20> dungeons{},keys{};
    unsigned equipment{},upgrades{},quest{},hearts{},tokens{},magic{};
    bool biggoron{},paused{};
};
inline std::mutex mutex;
inline std::optional<Snapshot> current;
template<class M> void Update(M& memory,bool randomized,bool paused) {
    std::optional<Snapshot> next;
    if(enabled && randomized) {
        constexpr unsigned save=0x587958;
        const auto play=memory.Read(0x5043d4+0xc).value_or(0);
        if(TitleScreen::Pointer(play,0x104) && (memory.Read(play+0x100).value_or(0)&0xffff)==0x203) {
            auto& s=next.emplace();
            // Read each aligned save word once on the game thread.
            std::array<unsigned,45> words{};
            for(unsigned i=0;i<words.size();++i) {
                const auto word=memory.Read(save+0x38+4*i);
                if(!word){next.reset();break;}
                words[i]=*word;
            }
            if(next) {
                const auto byte=[&](unsigned n){return (words[(n-0x38)/4]>>(8*(n%4)))&255;};
                for(unsigned i=0;i<s.items.size();++i)s.items[i]=byte(0x8c+i);
                for(unsigned i=0;i<s.ammo.size();++i)s.ammo[i]=byte(0xa6+i);
                for(unsigned i=0;i<s.dungeons.size();++i) {
                    s.dungeons[i]=byte(0xc0+i);
                    s.keys[i]=i<19 && byte(0xd4+i)<128?byte(0xd4+i):0;
                }
                s.equipment=words[(0xb4-0x38)/4]>>16;
                s.upgrades=words[(0xb8-0x38)/4];s.quest=words[(0xbc-0x38)/4];
                s.hearts=(byte(0x42)|(byte(0x43)<<8))/16;s.tokens=byte(0xe8)|(byte(0xe9)<<8);
                s.magic=byte(0x4e)?1+bool(byte(0x50)):0;s.biggoron=byte(0x52);s.paused=paused;
            }
        }
    }
    std::scoped_lock lock{mutex};current=next;
}
struct Cell {unsigned icon;bool owned;int quantity=-1,capacity=-1;const char* label=nullptr;};
template<class Add> void Cells(const Snapshot& s,Section section,Add add) {
    const auto level=[&](unsigned shift,unsigned bits=7){return (s.upgrades>>shift)&bits;};
    if(section==Inventory) {
        constexpr unsigned ghosts[]{0,1,2,3,4,5,6,7,9,10,12,13,14,15,16,17,18,19,20,20,20,20,45,36};
        constexpr int stock[]{10,20,20,30,-1,-1,30,-1,50,-1,-1,-1,-1,-1,10};
        constexpr int shifts[]{17,20,3,0,-1,-1,14};
        for(unsigned i=0;i<24;++i) {
            const bool owned=s.items[i]<=58;
            Cell c{owned?s.items[i]:ghosts[i],owned};
            if(i<std::size(stock) && stock[i]>=0) {
                c.quantity=s.ammo[i];c.capacity=stock[i];
                if(i<std::size(shifts) && shifts[i]>=0)c.capacity+=10*(std::clamp(int(level(shifts[i])),1,3)-1);
            }
            add(c);
        }
    } else if(section==Equipment) {
        constexpr unsigned masks[]{0,1,2,8,9,10,4,5,6,12,13,14};
        constexpr unsigned icons[]{59,60,61,65,66,67,62,63,64,68,69,70};
        for(unsigned i=0;i<12;++i) {
            const bool owned=s.equipment&(1u<<masks[i]);
            add(Cell{i==2 && owned && !s.biggoron?85u:icons[i],owned});
        }
    } else if(section==Misc) {
        const auto upgrade=[&](unsigned base,unsigned value,unsigned max) {
            add(Cell{base+(value?std::min(value,max)-1:0),value>0});
        };
        upgrade(80,level(6),3);upgrade(83,level(9),2);upgrade(86,level(12,3),2);
        add(Cell{114,s.hearts!=0,int(s.hearts)});add(Cell{115,(s.quest>>28)!=0,int(s.quest>>28)});
        upgrade(120,s.magic,2);
        add(Cell{112,bool(s.quest&(1<<22))});add(Cell{113,s.tokens!=0,int(s.tokens)});
        add(Cell{111,bool(s.quest&(1<<21))});
    } else if(section==Rewards || section==Songs) {
        const auto group=[&](unsigned icon,unsigned bit,unsigned count){
            for(unsigned i=0;i<count;++i)add(Cell{icon+i,bool(s.quest&(1u<<(bit+i)))});
        };
        if(section==Rewards){group(108,18,3);group(102,0,6);}
        else {group(96,12,6);group(90,6,6);}
    } else {
        constexpr const char* names[]{"Deku","DC","Jabu","Forest","Fire","Water","Spirit","Shadow","Well","Ice","Tower","GTG","Fort","Castle"};
        for(unsigned i=0;i<std::size(names);++i) {
            if(i<=9)for(unsigned bit:{2u,1u})add(Cell{116+bit,bool(s.dungeons[i]&(1u<<bit)),-1,-1,names[i]});
            if(i>=3 && i!=9 && i!=10)add(Cell{119,s.keys[i]>0,int(s.keys[i]),-1,names[i]});
            if((i>=3 && i<=7) || i==10)add(Cell{116,bool(s.dungeons[i]&1),-1,-1,names[i]});
        }
    }
}
void Draw(std::uint64_t texture,bool editing,float scale);
}
