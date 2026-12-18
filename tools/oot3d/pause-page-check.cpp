// SPDX-License-Identifier: GPL-2.0-or-later
#include "oot3d/pause_input.h"
#include "oot3d/control_swap.h"
#include "oot3d/interpolation_state.h"
#include <cassert>
#include <iostream>
#include <map>
#include <vector>
using namespace OOT3D::PauseMenu;
struct Memory {
    std::map<U32,U32> words;
    std::optional<U32> Read(U32 a) {
        auto i=words.find(a);return i==words.end()?std::nullopt:std::optional<U32>{i->second};
    }
    void Write(U32 a,U32 v) {assert(words.contains(a));words[a]=v;}
};
int main() {
    Memory m;
    for(const auto& s:Sites){m.words[s.pc]=s.instruction;m.words[s.pc+4]=s.following;}
    m.words[0x41ec2c]=0xe92d40f0;m.words[0x41eec8]=UI;
    constexpr U32 play=0x8000000,model=0x8100000,mesh=0x8200000,src=0x8300000,dst=0x8400000;
    m.words[UI+0xc]=play;m.words[UI+0x14]=1;m.words[UI+0x20]=0;m.words[UI+0x24]=1;
    m.words[play+0x100]=3;m.words[0x50af34+0x34]=2;
    m.words[0x5066f8+0x20]=model;m.words[model]=0x4ebd60;m.words[model+4]=mesh;
    const auto page=[&](U32 items,U32 gear) {m.words[0x5066f8+0x34]=items;m.words[0x50446c+0x18]=gear;};
    MenuInput input;
    std::uint64_t input_frame=0;
    const auto poll=[&](U32 raw,bool touch,U32 filtered,unsigned x=220,bool live=true) {
        U32 buttons=raw;assert(input.Filter(m,buttons,live,input_frame)==touch);assert(buttons==filtered);
        if(touch)assert(input.touch_x==x);
    };
    page(2,0);
    poll(MenuInput::R,true,0,170); // R invokes the native Map card.
    assert(input.HiddenTouch(170,220) && !input.HiddenTouch(220,220));
    page(0,0);poll(MenuInput::R,false,0); // Accepted transition ends touch immediately.
    assert(input.HiddenTouch(100,220) && input.HiddenTouch(220,220));
    assert(!input.HiddenTouch(170,100)); // Map content remains interactive.
    poll(0,false,0);poll(MenuInput::L,true,0); // L invokes Items.
    page(1,0);poll(MenuInput::L,false,0); // Stop on entrance, not just stable browsing.
    poll(0,false,0);page(2,0);
    for(unsigned i=0;i<25;++i)poll(MenuInput::R,i<10,0,170); // Holding never repeats.
    poll(0,false,0);poll(MenuInput::R,true,0,170);
    poll(MenuInput::R|MenuInput::B,false,MenuInput::B); // B cancels a pending switch.
    poll(0,false,0);poll(MenuInput::R|MenuInput::Start,false,MenuInput::R|MenuInput::Start);
    page(8,0);poll(0,false,0);poll(MenuInput::R,false,MenuInput::R); // Equip modal unchanged.
    page(2,0);poll(0,false,0);poll(MenuInput::L,true,0,100); // Items -> Gear.
    poll(MenuInput::L,true,0,100); // Touch lasts until the native switch is accepted.
    page(0,1);poll(MenuInput::L,false,0);
    page(0,2);poll(0,false,0);poll(MenuInput::L,false,0); // No Gear -> Map wrap.
    poll(MenuInput::L,false,0);
    poll(0,false,0);poll(MenuInput::R,true,0); // Gear -> Items.
    poll(MenuInput::R,true,0); // The old Gear page must not cancel this request.
    page(1,0);poll(MenuInput::R,false,0);
    page(2,0);poll(MenuInput::R,false,0); // Holding R cannot skip through to Map.
    poll(0,false,0);poll(MenuInput::R,true,0,170);
    page(0,0);poll(MenuInput::R,false,0);
    poll(0,false,0);poll(MenuInput::R,false,0); // No Map -> Gear wrap.
    page(0,0);poll(0,false,0);poll(MenuInput::L|MenuInput::R,false,MenuInput::L|MenuInput::R);
    m.words[UI+0x14]=0;poll(0,false,0);poll(MenuInput::R,false,MenuInput::R); // Gameplay unchanged.
    poll(0,false,0);poll(MenuInput::Select,true,0); // No live map controller: retain Items.
    m.words[UI+0x14]=1;page(1,0);poll(MenuInput::Select,false,0);
    poll(0,false,0);page(2,0);poll(MenuInput::R,false,MenuInput::R,220,false); // Movie input untouched.
    poll(0,false,0);m.words[Sites[0].pc]^=1;poll(MenuInput::R,false,MenuInput::R);
    assert(!input.HiddenTouch(170,220));m.words[Sites[0].pc]^=1;

    // Reopen each native page directly, without an intermediate Items page.
    for(const auto remembered:{MenuInput::Target::Items,MenuInput::Target::Gear,MenuInput::Target::Map}) {
        input={};m.words[UI+0x14]=1;m.words[0x54ac4c]=0x01000000;
        page(remembered==MenuInput::Target::Items?2:0,remembered==MenuInput::Target::Gear?2:0);
        m.words[0x506cb0+0x38]=remembered==MenuInput::Target::Map?2:0;
        poll(0,false,0);assert(input.last_page==remembered);
        poll(MenuInput::Select,true,0,30); // Native Back touch.
        poll(MenuInput::Select,true,0,30);
        m.words[0x54ac4c]=0;page(0,0); // Closing controllers are not a new Map page.
        poll(MenuInput::Select,false,0);assert(input.last_page==remembered);
        m.words[UI+0x14]=0;m.words[0x506cb0+0x38]=0;
        for(unsigned i=0;i<20;++i)poll(MenuInput::Select,false,0); // Held Select cannot reopen.
        poll(0,false,0);
        const unsigned x=remembered==MenuInput::Target::Map?170:remembered==MenuInput::Target::Gear?100:220;
        poll(MenuInput::Select,true,0,x);
        poll(MenuInput::Select,true,0,x);
        m.words[UI+0x14]=1;m.words[0x54ac4c]=0x01000000;
        page(remembered==MenuInput::Target::Items?1:0,remembered==MenuInput::Target::Gear?1:0);
        m.words[0x506cb0+0x38]=remembered==MenuInput::Target::Map?1:0;
        poll(MenuInput::Select,false,0); // Stop touching as soon as opening is accepted.
        for(unsigned i=0;i<20;++i)poll(MenuInput::Select,false,0); // Held opening key cannot close.
        assert(input.last_page==remembered);
        poll(0,false,0);
        m.words[OOT3D::SaveMenu::Owner+0x28]=2;
        poll(MenuInput::Select,false,0);assert(input.last_page==remembered);
        m.words[OOT3D::SaveMenu::Owner+0x28]=0;
    }

    // A brief or held Back press in every equip phase closes exactly once
    // on return to browsing. Do not forward a held sword input on resume.
    for(U32 start:{9u,10u,11u})for(bool held:{false,true}) {
        input={};page(start,0);
        poll(MenuInput::B,false,0);
        const auto raw=held?MenuInput::B:0u;
        for(U32 state=start;state<=11;++state) {
            page(state,0);
            for(int i=0;i<12;++i)poll(raw,false,0);
        }
        page(2,0);poll(raw,true,0,30);
        assert(input.target==MenuInput::Target::Close && input.last_page==MenuInput::Target::Items);
        m.words[0x54ac4c]=0;poll(raw,false,0);
        m.words[UI+0x14]=0;poll(raw,false,0);
        poll(0,false,0);poll(MenuInput::B,false,MenuInput::B);
        m.words[UI+0x14]=1;m.words[0x54ac4c]=0x01000000;
    }
    input={};
    for(U32 state:{2u,8u,12u}) {
        page(state,0);poll(0,false,0);poll(MenuInput::B,false,MenuInput::B);
        page(2,0);poll(0,false,0);
    }
    page(9,0);poll(MenuInput::B,false,0);
    page(0,2);poll(0,false,0);page(2,0);poll(0,false,0);
    page(11,0);poll(MenuInput::B,false,0);
    m.words[UI+0x14]=0;poll(0,false,0);
    m.words[UI+0x14]=1;page(2,0);poll(0,false,0);

    // Start/Select are remapped before the Items shortcut. A remembered
    // world map cannot be opened during a rematch, so open Items directly.
    for(bool swap:{false,true}) {
        OOT3D::ControlSwap::Input mapping;
        OOT3D::ControlSwap::enabled=swap;
        U32 buttons=0;mapping.Filter(buttons,true);
        input={};input.last_page=MenuInput::Target::Map;
        m.words[OOT3D::BossChallenge::Owner+0x3ec]=2;
        m.words[OOT3D::BossChallenge::Owner+8]=0x10108;
        m.words[UI+0x14]=0;
        buttons=swap?MenuInput::Start:MenuInput::Select;
        mapping.Filter(buttons,true);poll(buttons,true,0,220);
        m.words[UI+0x14]=1;page(1,0);poll(buttons,false,0);
        poll(0,false,0);
        constexpr U32 dialog=0x8700000;
        m.words[OOT3D::DeathMenu::ControllerPointer]=dialog;
        m.words[dialog+8]=0x1010e;poll(buttons,false,0);
        buttons=swap?MenuInput::Select:MenuInput::Start;
        mapping.Filter(buttons,true);poll(buttons,false,MenuInput::Start);
        m.words[dialog+8]=0;
    }
    OOT3D::ControlSwap::enabled=false;
    m.words[OOT3D::BossChallenge::Owner+8]=0;
    m.words[UI+0x14]=1;

    // The opening request starts once per press, with either mapping.
    m.words[UI+0x14]=0;
    for (U32 button : {MenuInput::Start,MenuInput::Select}) {
        input={};
        const bool touch=button==MenuInput::Select;
        poll(button,touch,touch?0:button);
        assert(input.opening_pressed);
        poll(button,touch,touch?0:button);
        assert(!input.opening_pressed);
        m.words[UI+0x14]=1;poll(0,false,0);
        poll(button,touch,touch?0:button,touch?30:220);
        assert(!input.opening_pressed);
        m.words[UI+0x14]=0;
    }
    input={};m.words[0x50af34+0x34]=0;
    poll(MenuInput::Start,false,MenuInput::Start);assert(!input.opening_pressed);
    poll(0,false,0);
    poll(MenuInput::Select,false,0);assert(!input.opening_pressed);
    m.words[0x50af34+0x34]=2;m.words[UI+0x14]=1;
    using namespace OOT3D::Interpolation;
    ResetPauseHold();
    const auto native=std::make_shared<const unsigned>(0);
    const auto midpoint=std::make_shared<const unsigned>(1);
    // Death Mountain Crater heat warning: repeated presses produce native and
    // intermediate gameplay frames, but the native menu never becomes active.
    for (auto key : {MenuInput::Select,MenuInput::Start}) {
        ResetPauseHold();input={};m.words[UI+0x14]=0;
        for (input_frame=9663;input_frame<9699;++input_frame) {
            const bool press=(input_frame-9663)%12==0;
            U32 buttons=press?key:0;
            const bool touch=input.Filter(m,buttons,true,input_frame);
            if (input.opening_pressed) RequestPauseInput(input_frame);
            else if (touch) ContinuePauseTouch(input_frame);
            for (bool intermediate : {true,false}) {
                const auto scene=intermediate?midpoint:native;
                assert(!PresentPauseScene(input_frame,false,
                    {false,scene,false,input_frame,intermediate,true}));
                assert(displayed_scene==scene && !paused_scene && opening_frames.empty());
            }
            assert(!awaiting_menu_buffer && !MenuBackdrop(input_frame,MenuPage::None));
        }
    }
    ResetPauseHold();m.words[UI+0x14]=1;
    PauseDisplayBuffers displays;
    displays.Transfer(0x1000,PauseDisplaySample{false,native});
    displays.Transfer(0x2000,PauseDisplaySample{false,midpoint});
    assert(displays.Read(0x1000)->scene==native);
    displays.Transfer(0x2000,PauseDisplaySample{true,{}});
    assert(displays.Read(0x2000)->menu && !displays.Read(0x1000)->menu);
    displays.Transfer(0x1000,{});
    assert(!displays.Read(0x1000) && displays.Read(0x2000)->menu);
    for (auto page : {MenuPage::Items,MenuPage::Gear,MenuPage::Map,MenuPage::Save}) {
        for (const auto& opening : {native,midpoint}) {
            ResetPauseHold();
            guest_frames=100;
            assert(!PresentPauseScene(100,false,{false,opening==native?midpoint:native}));
            RequestPauseInput(100);
            ContinuePauseTouch(101);
            assert(!PresentPauseScene(102,false,{false,opening}));
            guest_frames=103;
            NativePauseActive(true);
            assert(PresentPauseScene(103,false,{false,native}));
            assert(MenuBackdrop(104,page)==opening);
            assert(!PresentPauseScene(104,false,{true,opening}));
            assert(PresentPauseScene(105,false,{false,native}));
            guest_frames=120;
            NativePauseActive(false);
            assert(!MenuBackdrop(120,page));
            assert(PresentPauseScene(119,false,{false,opening}));
            assert(MenuBackdrop(120,MenuPage::None)==opening);
            // Even a recycled LCD buffer with the right world can have the old HUD.
            assert(PresentPauseScene(121,false,{false,opening,false}));
            assert(!PresentPauseScene(121,false,{false,opening,true}));
            assert(displayed_scene==opening && MenuBackdrop(120,MenuPage::None)==opening);
            assert(!MenuBackdrop(121,MenuPage::None));
            assert(!PresentPauseScene(122,false,{false,native}));
        }
    }
    // Remembered Map: four menu-tagged preparation swaps precede the
    // first draw using the world pinned when the game accepted the pause.
    for (bool backdrop_available : {true,false}) {
        ResetPauseHold();
        guest_frames=1292;
        PresentPauseScene(1292,false,{false,midpoint,false,1291,true});
        NativePauseActive(true);
        assert(PresentPauseScene(1293,false,{false,native,false,1292}));
        guest_frames=1294;
        for (unsigned frame=1296;frame<1300;++frame)
            assert(PresentPauseScene(frame,false,{true,{}}) && displayed_scene==midpoint);
        assert(MenuBackdrop(1299,MenuPage::Map)==midpoint);
        if (backdrop_available) {
            assert(!PresentPauseScene(1300,false,{true,midpoint}));
            assert(!PresentPauseScene(1301,false,{true,{}})); // Later tab navigation.
        } else {
            assert(PresentPauseScene(1300,false,{true,native}));
            assert(!PresentPauseScene(1304,false,{true,{}})); // Unsupported surface.
        }
    }
    // Trace from a moving pause: the native LCD still has two gameplay
    // draws queued behind the visible midpoint. Replaying the midpoint alone
    // jumps directly to the live position on the following swap.
    for (auto page : {MenuPage::Items,MenuPage::Gear,MenuPage::Map,MenuPage::Save}) {
        ResetPauseHold();
        const auto next=std::make_shared<const unsigned>(2);
        guest_frames=102;
        PresentPauseScene(102,false,{false,midpoint,false,101,true});
        NativePauseActive(true);
        assert(PresentPauseScene(102,false,{false,native,false,101}));
        assert(PresentPauseScene(103,false,{false,native,false,101})); // Repeated LCD transfer.
        assert(PresentPauseScene(103,false,{false,next,false,102}));
        assert(MenuBackdrop(106,page)==midpoint);
        PresentPauseScene(107,false,{true,midpoint});
        guest_frames=140;
        NativePauseActive(false);
        unsigned draw=140;
        for (const auto& expected : {midpoint,native,next}) {
            assert(ResumeNeedsWorldHold(draw));
            assert(MenuBackdrop(draw,MenuPage::None)==expected);
            assert(PresentPauseScene(draw,false,{false,native,false,101}));
            assert(!PresentPauseScene(draw+1,false,{false,expected,true,draw}));
            assert(MenuBackdrop(draw,MenuPage::None)==expected);
            ++draw;
        }
        assert(!ResumeNeedsWorldHold(draw));
        assert(!MenuBackdrop(draw,MenuPage::None));
    }
    // Moving at 60 Hz: an intermediate can arrive at the presenter, or only
    // with its native LCD when the guest has already switched to the menu.
    for (bool pin_midpoint : {false,true}) {
        for (bool submitted_midpoint : {false,true}) {
            ResetPauseHold();
            const auto middle=std::make_shared<const unsigned>(3);
            const auto last=std::make_shared<const unsigned>(4);
            guest_frames=915;
            PresentPauseScene(915,false,{false,native,false,914,pin_midpoint,true});
            NativePauseActive(true);
            if (pin_midpoint)
                PresentPauseScene(915,false,{false,midpoint,false,914,false,true,native});
            if (submitted_midpoint)
                PresentPauseScene(916,false,{false,middle,false,915,true,true});
            PresentPauseScene(916,false,{false,last,false,915,false,true,middle});
            PresentPauseScene(917,false,{false,last,false,915,false,true,middle});
            guest_frames=951;
            NativePauseActive(false);
            std::vector<PauseScene> expected{native};
            if (pin_midpoint) expected.push_back(midpoint);
            expected.push_back(middle);
            expected.push_back(last);
            PresentationClock clock;
            unsigned frame=951;
            for (const auto& scene : expected) {
                assert(ScheduleResumeTick(frame));
                assert(MenuBackdrop(frame,MenuPage::None)==scene);
                assert(clock.Next(frame+1,0,true,frame*17,30,true)==Presentation::Native);
                assert(!PresentPauseScene(frame+1,false,{false,scene,true,frame,false,true}));
                ++frame;
            }
            assert(!ScheduleResumeTick(frame) && !ResumeNeedsWorldHold(frame));
            assert(!MenuBackdrop(frame,MenuPage::None));
            assert(clock.Next(frame+1,0,true,frame*17,30)==Presentation::Pair);
            assert(clock.Next(frame+1,0,true,frame*17,30)==Presentation::Skip);
            assert(clock.Next(frame+2,0,true,frame*17+33,30)==Presentation::Pair);
            assert(clock.Next(frame+3,0,false,frame*17+66,30)==Presentation::Native);
        }
    }
    for (unsigned scenario=0;scenario<4;++scenario) {
        ResetPauseHold();
        guest_frames=200;
        PresentPauseScene(200,false,{false,midpoint});
        NativePauseActive(true);
        guest_frames=205;NativePauseActive(false,scenario!=0);
        if (scenario==1) PresentPauseScene(205,true,{false,native}); // Resize.
        if (scenario==2) ResetPauseHold();
        assert(!MenuBackdrop(scenario==3?210:206,MenuPage::None));
    }
    ResetPauseHold();

    // A single short press survives many HID polls before the guest samples it.
    m.words[UI+0x14]=0;
    for (auto key : {MenuInput::Select,MenuInput::Start}) {
        const bool touch=key==MenuInput::Select;
        input={};input_frame=30;
        poll(key,touch,touch?0:key);
        for (unsigned i=0;i<30;++i) poll(0,touch,touch?0:key);
        ++input_frame;poll(0,touch,touch?0:key);
        input_frame+=4;poll(0,false,0);
    }
    m.words[UI+0x14]=1;

    // Hidden cards are collapsed in fresh geometry and absent from touch mapping.
    constexpr std::array<Part,4> cards{Back,GearTab,MapTab,ItemsTab};
    constexpr std::array<float,5> xs{0,64,140,198,256};
    for(unsigned q=0;q<4;++q) {
        const std::array<float,12> v{xs[q],202,0,xs[q+1],202,0,xs[q],240,0,xs[q+1],240,0};
        for(unsigned i=0;i<12;++i){m.words[src+48*q+4*i]=std::bit_cast<U32>(v[i]);m.words[dst+48*q+4*i]=0;}
    }
    SetLayout({},false);motion_x=motion_slots=motion_y=0;
    for(unsigned mode=0;mode<3;++mode) {
        const bool items=mode==0,gear=mode==1;page(items?2:0,gear?2:0);
        assert(CopyPositions(m,mesh,dst,src,192));
        for(unsigned q=0;q<4;++q) {
            const bool visible=q!=2 && (items || gear);
            assert(TabVisible(cards[q],items,gear)==visible);
            for(unsigned i=0;i<12;i+=3) {
                const U32 expected=visible?m.words.at(src+48*q+4*i):m.words.at(src+48*q);
                assert(m.words.at(dst+48*q+4*i)==expected);
            }
            const float x=(xs[q]+xs[q+1])/2,y=220;
            const auto hit=MapPointer(.5f+(x-160)*Scale/400,
                .5f+((y-120)*Scale+OffsetY)/240,400,{},items,gear);
            assert(bool(hit)==visible);
        }
    }
    std::cout<<"Pause page shortcuts, remembered tabs, Select close/reopen, held buttons, cancellations, fallback, hidden cards and touch targets passed\n";
}
