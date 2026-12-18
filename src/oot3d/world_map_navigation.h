// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/title_hooks.h"

namespace OOT3D::WorldMapNavigation {
using TitleScreen::U32;
constexpr U32 SVC=0xfff09f, Owner=0x506cb0, Select=0x2f0910, Refresh=0x2f0998;
constexpr TitleScreen::Site Lookup{0x2f08f4,0xe5961048,0xe0801181};
constexpr unsigned Count=12;
using Points=std::array<float,Count*2>;

template<class M> bool CodeMatches(M& m) {
    // The world page has already handled touch, mirrored the coordinates
    // for MQ and decoded a native press or repeat before the table lookup.
    return m.Read(Lookup.pc)==Lookup.instruction && m.Read(Lookup.pc+4)==Lookup.following &&
        m.Read(0x2f06ec)==0xe28d7070 && m.Read(0x2f0a04)==Owner &&
        m.Read(0x2d23d8)==0xe5900018 && m.Read(Select)==0xe596002c &&
        m.Read(Select+8)==0xebff86ad && m.Read(Refresh)==0xe5960048;
}

inline unsigned Destination(const Points& points,U32 visible,unsigned current,unsigned direction) {
    // Native directions run clockwise from up. Treat a diagonal as one
    // step along whichever adjacent axis has the better aligned neighbour.
    if(direction&1) {
        const auto a=Destination(points,visible,current,direction-1);
        const auto b=Destination(points,visible,current,(direction+1)%8);
        if(a==current || a==b)return b;
        if(b==current)return a;
        const auto score=[&](unsigned i) {
            const float x=(points[2*i]-points[2*current])*(direction<4?1:-1);
            const float y=(points[2*i+1]-points[2*current+1])*(direction==1 || direction==7?-1:1);
            return std::hypot(x,y)+std::abs(x-y);
        };
        const auto sa=score(a),sb=score(b);
        return sa==sb?std::min(a,b):sa<sb?a:b;
    }
    unsigned best=current;
    float best_score=INFINITY;
    const bool horizontal=direction==2 || direction==6;
    for(unsigned i=0;i<Count;++i) {
        if(i==current || !(visible&(1u<<i)))continue;
        const float x=points[2*i]-points[2*current],y=points[2*i+1]-points[2*current+1];
        const float forward=(horizontal?x:y)*(direction==2 || direction==4?1:-1);
        const float lateral=std::abs(horizontal?y:x);
        const float distance=std::hypot(x,y);
        // Allow a little overlap between directions for close neighbours
        // such as Gerudo Fortress and Gerudo Valley.
        const float spread=distance<=32.f?1.25f:1.f;
        if(forward<=0 || lateral>forward*spread)continue;
        const float score=distance+lateral;
        if(score<best_score) {best_score=score;best=i;}
    }
    return best;
}

template<class M,class R> void Navigate(M& m,R& r,bool enabled) {
    r[1]=m.Read(r[6]+0x48).value_or(0); // Displaced LDR for native fallback.
    if(!enabled || r[6]!=Owner || r[0]>=8 || r[1]>=Count || r[7]!=r[13]+0x70)return;
    const U32 markers=m.Read(Owner+0x2c).value_or(0);
    Points points;
    if(!TitleScreen::Pointer(markers,0x18+4*Count) || !TitleScreen::ReadFloats(m,r[7],points))return;
    U32 visible=0;
    for(unsigned i=0;i<Count;++i) {
        // Same availability check as the game's selection routine at 2d23d4.
        const auto flag=m.Read(markers+0x18+4*i);
        if(!flag)return;
        if(*flag)visible|=1u<<i;
    }
    const unsigned next=Destination(points,visible,r[1],r[0]);
    if(next==r[1]) {r[15]=Refresh;return;}
    r[4]=next;
    r[8]=0xff;
    r[15]=Select; // Native validation, sound, label and cursor update.
}
}
