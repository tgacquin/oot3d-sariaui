// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/arrow_cycle.h"
#include "oot3d/master_quest.h"

namespace OOT3D::Randomizer {
constexpr TitleScreen::Site TradeMenuSite{0x434b80,0xe5940034,0xe3500008};
}

namespace OOT3D::Randomizer::TradeItems {
using TitleScreen::U32;
constexpr U32 SVC=0xfff411, Items=0x5066f8, Save=0x587958, RegisterSprite=0x2f8d74;
constexpr U32 SoundPlayerSVC=0xfff412, ItemPlayer=0x04000001, SystemPlayer=0x04000004;
constexpr TitleScreen::Site SoundPlayerSite{0x30cc4c,0xe59d8048,0xe3540000};
constexpr U32 RefreshSelection=0x2eb72c, PlaySound=0x37547c;
constexpr U32 AdultSlot=0x16, ChildSlot=0x17, PocketEgg=0x2d, ClaimCheck=0x37;
constexpr U32 WeirdEgg=0x21, Chicken=0x22, Letter=0x23, Keaton=0x24, SoldOut=0x2c;
constexpr U32 Ownership=Save+0xec+0x60*0x1c+0x10;

constexpr U32 Grid(U32 age) {return Save+(age?0x138a:0x13a2);}

struct Choice {
    U32 index=0,slot=0,current=0,next=0;
    U32 Key() const {return next ? (index<<24)|(slot<<16)|(current<<8)|next : 0;}
};

template<class M> Choice Hovered(M& m) {
    if(m.Read(Items+0x34)!=2 || !PauseMenu::Active(m) || PauseMenu::Closing(m) ||
       SaveMenu::Active(m) || PauseMenu::ArrowChooserOpen(m))return {};
    const U32 index=m.Read(Items+0x64).value_or(24),age=m.Read(Save+4).value_or(2);
    if(index>=24 || age>1)return {};
    const U32 slot=ArrowCycle::Byte(m,Grid(age)+index);
    if(slot!=AdultSlot && slot!=ChildSlot)return {};
    const U32 current=ArrowCycle::Byte(m,Save+0x8c+slot), owned=m.Read(Ownership).value_or(0);
    if(slot==AdultSlot && current>=PocketEgg && current<=ClaimCheck) {
        constexpr U32 count=ClaimCheck-PocketEgg+1;
        for(U32 step=1;step<count;++step) {
            const U32 bit=(current-PocketEgg+step)%count;
            if(owned&(1u<<bit))return {index,slot,current,PocketEgg+bit};
        }
    }
    if(slot!=ChildSlot || current<WeirdEgg || current>SoldOut || ((owned>>16)&3)!=3)return {};
    if(current>Chicken)return {index,slot,current,(owned&(1u<<18))?Chicken:WeirdEgg};
    const auto mask_flags=m.Read(Save+0xf0c); // itemGetInf[2] and [3]
    if(!mask_flags)return {};
    if(!(*mask_flags&8))return {index,slot,current,Letter};
    const U32 mask=(owned>>19)&7;
    if(mask<4 && (*mask_flags&(1u<<(24+mask)))) {
        const auto events=m.Read(Save+0xefc); // eventChkInf[8]
        if(!events)return {};
        if(!(*events&(1u<<(12+mask))))
            return index%6==5 ? Choice{} : Choice{index,slot,current,SoldOut};
    }
    return {index,slot,current,Keaton+mask};
}

// Publish the exact hover to the hotkey thread. A cursor/ownership change
// invalidates an outstanding press, even when both slots can be cycled.
constexpr U32 Pressed=1u<<31;
inline std::atomic<U32> hover{0};
inline void Click() {
    U32 key=hover.load();
    if(key && !(key&Pressed))hover.compare_exchange_strong(key,key|Pressed);
}
inline bool Consume(Choice choice) {
    const auto key=choice.Key();
    return hover.exchange(key)==(key|Pressed) && key!=0;
}
struct Hook {
    std::array<U32,16> regs{};
    std::array<U32,64> ext{};
    U32 flags=0,fpflags=0;
    enum class Stage {Idle,Sprite,Selection,Sound};
    Stage stage=Stage::Idle;
    U32 index=0,icon_manager=0,hover_key=0;
    U32 remaining_cells=0,swapped_item=0;
    std::optional<std::int64_t> hop_start;
    std::optional<float> ItemHop(U32 manager,U32 grid_index,std::int64_t now) const {
        if(!hop_start || manager!=icon_manager || grid_index!=index || now<*hop_start ||
           now-*hop_start>=MasterQuest::HopUpUs+MasterQuest::HopDownUs)return {};
        return MasterQuest::RandomizerHop(now-*hop_start);
    }
    template<class M,class R> void SelectSoundPlayer(M& m,R& r) const {
        // SoundArchivePlayer's local SoundInfo holds the archive's original player.
        // Pause (2ddfd0) sets the item player's gain to zero. Use the system
        // player for this menu click, preserving its sequence, bank and volume.
        const U32 sp=r[13];
        r[8]=m.Read(sp+0x48).value_or(0);
        if(stage==Stage::Sound && sp<regs[13] && regs[13]-sp<0x1000 &&
           m.Read(regs[13]-12)==TradeMenuSite.pc && r[8]==ItemPlayer &&
           m.Read(sp+0x64)==MasterQuest::RandomizerToggleSound)r[8]=SystemPlayer;
    }
    template<class M,class R,class F> void Handle(M& m,R& r,F& f,U32& cpsr,U32& fpscr,std::int64_t now) {
        if(stage!=Stage::Idle) {r=regs;f=ext;cpsr=flags;fpscr=fpflags;}
        switch(stage) {
        case Stage::Idle: {
            const Choice choice=r[4]==Items?Hovered(m):Choice{};
            const U32 manager=m.Read(Items+0x3c).value_or(0);
            if(manager!=icon_manager || choice.Key()!=hover_key)hop_start.reset();
            if(!Consume(choice) || !TitleScreen::Pointer(manager,0x42c))break;
            regs=r;ext=f;flags=cpsr;fpflags=fpscr;
            index=choice.index;icon_manager=manager;hop_start=now;
            ArrowCycle::SetByte(m,Save+0x8c+choice.slot,choice.next);
            hover_key=Hovered(m).Key();hover=hover_key;
            // Cells sharing one inventory slot draw separate native sprites.
            // Update them together before refreshing the hovered model and text.
            const U32 grid=Grid(m.Read(Save+4).value());
            remaining_cells=0;swapped_item=choice.next;
            for(U32 i=0;i<24;++i)
                if(i!=index && ArrowCycle::Byte(m,grid+i)==choice.slot)remaining_cells|=1u<<i;
            stage=Stage::Sprite;
            r[0]=manager;r[1]=index;r[2]=choice.next;
            r[14]=TradeMenuSite.pc;r[15]=RegisterSprite;
            return;
        }
        case Stage::Sprite:
            if(remaining_cells) {
                const U32 cell=std::countr_zero(remaining_cells);
                remaining_cells&=remaining_cells-1;
                r[0]=icon_manager;r[1]=cell;r[2]=swapped_item;
                r[14]=TradeMenuSite.pc;r[15]=RegisterSprite;
                return;
            }
            // Same selection refresh as a completed equip at 434698. It reads
            // the new item from the active age grid and updates model and text.
            stage=Stage::Selection;
            r[0]=index;r[1]=1;r[14]=TradeMenuSite.pc;r[15]=RefreshSelection;
            return;
        case Stage::Selection:
            stage=Stage::Sound;
            r[0]=MasterQuest::RandomizerToggleSound;r[1]=0;r[2]=4;
            r[3]=m.Read(0x43045c).value_or(0);
            r[13]-=8; // Preserve the Items caller's locals across the audio call.
            m.Write(r[13],MasterQuest::RandomizerToggleVolume);
            m.Write(r[13]+4,m.Read(0x430458).value_or(0));
            r[14]=TradeMenuSite.pc;r[15]=PlaySound;
            return;
        case Stage::Sound:
            stage=Stage::Idle;
            break;
        }
        // RefreshSelection can reset the current rectangle to 42px. Resume before
        // the native selected layout so this very draw presents the new 52px icon.
        r[0]=m.Read(r[4]+0x34).value_or(0);
        r[15]=TradeMenuSite.pc+4;
    }
};
}
