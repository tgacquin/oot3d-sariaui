// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/arrow_cycle.h"
#include "oot3d/interpolation_state.h"

namespace OOT3D::FirstPersonAim {
struct Shoulder {
    bool previous{},captured{};
    unsigned slot{};
    template<class M> static unsigned HeldSlot(M& m) {
        if(!ItemUse::Gameplay(m))return 5;
        const auto play=m.Read(PauseMenu::UI+0xc).value_or(0);
        if((m.Read(play+0xa64).value_or(~0u)&0xffff)!=0 ||
           !Interpolation::FirstPersonMode(m.Read(play+0x364+0x18c).value_or(~0u)&0xffff))return 5;
        const auto player=m.Read(play+0x43c).value_or(0);
        if(!TitleScreen::Pointer(player,0x1ac))return 5;
        const auto held=m.Read(player+0x1a8).value_or(~0u);
        const unsigned weapon=(held>>16)&255, button=held&255;
        const auto bow=[](unsigned item){return item==3 || (item>=0x38 && item<=0x3a);};
        if(!bow(weapon) && weapon!=6 && weapon!=10 && weapon!=11 && weapon!=14)return 5;
        if(button==0)return 0; // B in a shooting gallery.
        const auto matches=[&](unsigned i) {
            const auto item=ArrowCycle::Byte(m,ArrowCycle::Save+0x80+i);
            return item==weapon || (bow(weapon) && bow(item));
        };
        if(button<=4 && matches(button))return button;
        for(unsigned i=1;i<=4;++i)if(matches(i))return i;
        return 5;
    }
    void Route(unsigned target,bool enabled,unsigned& pad,unsigned& triggers) {
        const bool down=(pad&0x100)!=0;
        if(down && !previous && enabled && target<5){captured=true;slot=target;}
        previous=down;
        if(!down){captured=false;return;}
        if(!captured)return;
        pad&=~0x100u; // Logical shield button after R/ZR swap.
        if(!enabled || target!=slot){slot=5;return;}
        constexpr unsigned button[]{2,0x800,0x400,0,0};
        if(slot<3)pad|=button[slot];
        else if(slot<5)triggers|=1u<<(slot-3);
    }
};
inline Shoulder firing;
}
