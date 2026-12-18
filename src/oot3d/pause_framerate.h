// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/pause_input.h"
#include "oot3d/interpolation_state.h"
#include "oot3d/pause_selection.h"
#include "oot3d/file_select_timing.h"
#include "oot3d/boss_challenge_layout.h"

namespace OOT3D::PauseFramerate {
using TitleScreen::U32;
constexpr U32 FirstSVC=0xfff120, Renderer=0x5be5b8;
// Original US code: frame deadline/accounting, preview angle, item-flight
// easing/duration, input repeat and the equip-completion effect's clock.
constexpr std::array<TitleScreen::Site,48> Sites{{
    {0x41af74,0xe2800002,0xe585008c},
    {0x3fd3c4,0xe2811002,0xe0800001},
    {0x425704,0xeeb80ac0,0xee200a2b},
    {0x4258c8,0xe2800001,0xe1c901b8},
    {0x4343b8,0xe0811fa1,0xe08000c1},
    {0x4343d8,0xe0811fa1,0xe08000c1},
    {0x434450,0xe0811fa1,0xe08000c1},
    {0x434470,0xe0811fa1,0xe08000c1},
    {0x4344a8,0xe3500004,0xc3a0000a},
    {0x434a0c,0xe3500006,0xe5840080},
    {0x42dc30,0xe352000c,0xb2822001},
    {0x42dc48,0xe3520003,0xe5862014},
    {0x42dc80,0xe351000c,0xb2811001},
    {0x42dc98,0xe3510003,0xe586101c},
    {0x434888,0xeef80ac0,0xed1f0a2b},
    {0x4348a4,0xeef80ae0,0xee000ac1},
    {0x4348f4,0xeef80ac0,0xed9f0ace},
    {0x434910,0xeef80ae0,0xee300a80},
    {0x43492c,0xeeb80ac0,0xee300ac0},
    {0x434948,0xeeb80ac0,0xee300ac0},
    {0x43499c,0xeef80ac0,0xed9f0aa4},
    {0x4349b8,0xeef80ae0,0xee300a80},
    {0x4349d4,0xeeb80ac0,0xee300ac0},
    {0x4349f0,0xeeb80ac0,0xee300ac0},
    {0x434a6c,0xeeb80ac0,0xee300ac0},
    {0x434a88,0xeeb80ac0,0xee300ac0},
    {0x434acc,0xeeb80ac0,0xee300ac0},
    {0x434ae8,0xeeb80ac0,0xee300ac0},
    {0x439430,0xe3a00001,0xe5850024}, // Prompt ready: retain opening until the fade completes.
    {0x43a65c,0xe3100001,0xe320f000}, // Post-save Continue/Quit: native pressed-A test.
    {0x43b168,0xe3a03000,0xe58d3000}, // Skip footer stone touch selection.
    {0x43b408,0xe3500002,0x1a00001c}, // Stop Down at the last settings row.
    {0x43b574,0xe5950030,0xe3500003}, // A accepts Options from every row.
    {0x43b0b4,0xe3a00001,0xe5850028}, // Options -> Save preparation.
    {0x2eb494,0xe594010c,0xeb001ded}, // Selected icon rectangle before helper copy.
    {0x41d548,0x13a0000c,0x1a000002}, // Boss selector initial held-input delay.
    {0x41d558,0xd3a00003,0xe25cc001}, // Boss selector repeat interval.
    {0x4346d4,0xe5846080,0xe2856008}, // Landing pulse begins after equip commit.
    {0x439554,0xe320f000,0xebfc081c}, // Save page vertical selection.
    {0x4396a0,0xe3a03000,0xe58d3000}, // Options touch / confirm, after the Back hit test.

    {0x452424,0xe320f000,0xebfa428c}, // Gameplay frame immediately before Play_Update.
    {0x42e128,0x0a00000d,0xe3a00f41}, // Magic meter growth/refill disables menu controls.
    {0x449960,0xe320f000,0xebfa653d}, // Alternate native caller of the same Play_Update.
    {0x439f24,0xe5840024,0xea000350}, // Save controller commits its new state.
    {0x43a9e0,0xea0000a2,0x0055a21c}, // Touch handler after updating the button geometry.
    {0x439868,0xe3a01001,0xe3a00000}, // Back cleanup: sound-enable argument.
    {0x43ac40,0xe3a01001,0xe3a00000}, // Continue cleanup: same argument.
    {0x42f080,0xe320f000,0x0a000079}, // Map opening after the HUD slide helper returns.
}};
// Save/Options use their own integer slide clock (owner+2c). Count in
// 60 Hz units, then evaluate the native positions at half-frame intervals.
// origin is the constant term in each original position expression; keeping
// it intact matters for panels sliding in and the offset prompt sliding out.
constexpr U32 SaveFirstSVC=0xfff160;
struct SaveSite {TitleScreen::Site code;float origin;};
constexpr std::array<SaveSite,32> SaveSites{{
    {{0x43935c,0xeeb80ac0,0xed8d0a07},-64},
    {{0x439398,0xeeb80ac0,0xed8d0a06},320},
    {{0x4393d8,0xeeb80ac0,0xed8d0a07},64},
    {{0x4393f8,0xe3500004,0xba00000d},0},
    {{0x4397cc,0xeeb80ac0,0xed8d0a07},0},
    {{0x439804,0xeeb80ac0,0xed8d0a06},0},
    {{0x439840,0xeeb80ac0,0xed8d0a07},0},
    {{0x439860,0xe3500004,0xbafffef3},0},
    {{0x43a0ec,0xeeb80ac0,0xed8d0a07},0},
    {{0x43a124,0xeeb80ac0,0xed8d0a06},0},
    {{0x43a160,0xeeb80ac0,0xed8d0a07},0},
    {{0x43a180,0xe3500004,0xba000015},0},
    {{0x43a220,0xeeb80ac0,0xed8d0a06},0},
    {{0x43a25c,0xeeb80ac0,0xed8d0a07},0},
    {{0x43a27c,0xe3500004,0xbaffffd6},0},
    {{0x43a2d4,0xeeb80ac0,0xed8d0a06},0},
    {{0x43a310,0xeeb80ac0,0xed8d0a07},0},
    {{0x43a330,0xe3500004,0xbaffffa9},0},
    {{0x43a378,0xe3500002,0xe584002c},0},
    {{0x43a4cc,0xeeb80ac0,0xed8d0a06},320},
    {{0x43a50c,0xeeb80ac0,0xed8d0a06},320},
    {{0x43a538,0xe3500004,0xbaffff27},0},
    {{0x43ab94,0xeeb80ac0,0xed8d0a06},0},
    {{0x43abd4,0xeeb80ac0,0xed8d0a07},-168},
    {{0x43ac0c,0xeeb80ac0,0xed8d0a06},0},
    {{0x43ac38,0xe3500004,0xba000008},0},
    {{0x43af58,0xeeb80ac0,0xed8d0a06},320},
    {{0x43af98,0xeeb80ac0,0xed8d0a07},64},
    {{0x43afb8,0xe3500004,0x03a01002},0},
    {{0x43affc,0xeeb80ac0,0xed8d0a06},0},
    {{0x43b038,0xeeb80ac0,0xed8d0a07},0},
    {{0x43b058,0xe3500004,0x12800001},0},
}};
inline U32 Instruction(U32 pc,U32 word) {
    for(unsigned i=0;i<Sites.size();++i)
        if(pc==Sites[i].pc && word==Sites[i].instruction)return 0xef000000|(FirstSVC+i);
    for(unsigned i=0;i<SaveSites.size();++i)
        if(pc==SaveSites[i].code.pc && word==SaveSites[i].code.instruction)return 0xef000000|(SaveFirstSVC+i);
    return word;
}
template<class M> bool CodeMatches(M& m) {
    for(const auto& s:Sites)
        if(m.Read(s.pc)!=std::optional<U32>{s.instruction} ||
           m.Read(s.pc+4)!=std::optional<U32>{s.following})return false;
    for(const auto& s:SaveSites)
        if(m.Read(s.code.pc)!=std::optional<U32>{s.code.instruction} ||
           m.Read(s.code.pc+4)!=std::optional<U32>{s.code.following})return false;
    // Pane timing shares the existing description hook; require it too.
    return m.Read(0x42f078)==0xebfb024d && m.Read(0x2efd68)==0xe2800001 &&
           m.Read(0x2efd74)==0xe3500004 && m.Read(0x2fd8e4)==0x01000486 && m.Read(0x2fd8d8)==0x54ac24 &&
           m.Read(0x2fd8dc)==0x54ac20 && m.Read(0x2fd8c0)==0xeb01deed &&
           m.Read(0x439658)==SaveMenu::Owner && m.Read(0x4395e8)==0xe3a03000 &&
           m.Read(0x439720)==0xe320f000 && m.Read(0x43ae7c)==0x587958 &&
           m.Read(0x43b590)==0xe5c8002d && m.Read(0x43b598)==0xe5c603d8 &&
           m.Read(0x43b5a0)==0xe5c8000f && m.Read(0x2f2d7c)==std::optional<U32>{0xeeb00a68} &&
           m.Read(0x41af84)==std::optional<U32>{0x54cc34};
}
inline U32 Compare(U32 cpsr,U32 a,U32 b) {
    const U32 result=a-b;
    return (cpsr&0x0fffffff)|(result&0x80000000)|(result==0?0x40000000:0)|
        (a>=b?0x20000000:0)|(((a^b)&(a^result)&0x80000000)>>3);
}
struct Hook {
    FileSelectTiming::Hook file;
    PauseSelection::State selection;
    bool fast=false, death_fast=false, death_half=false,boss_fast=false;
    template<class M> static bool BossSelector(M& m) {
        const U32 state=m.Read(BossChallenge::Owner+8).value_or(0)&255;
        return BossChallenge::Loaded(m) && !BossChallenge::InBattle(m) && ((state>=1 && state<=7) || state==13);
    }
    U32 paused_play=0, paused_scene_id=0;
    bool resume_update_pending=false,resume_hold_started=false;
    bool resume_single_tick=false;
    template<class M> bool SamePausedGame(M& m,U32 play) const {
        return play && play==paused_play && m.Read(play+0x104)==paused_scene_id &&
            m.Read(PauseMenu::UI+0x20)==0 && !SaveMenu::Quitting(m) &&
            (m.Read(play+0x5c2c).value_or(~0u)&0xff00)==0;
    }
    template<class M> static bool GameplaySave(M& m,U32 play) {
        return SaveMenu::Active(m) && TitleScreen::Pointer(play,0x108) &&
            (m.Read(play+0x100).value_or(0)&255)==3 && m.Read(PauseMenu::UI+0x20)==0 &&
            !DeathMenu::Active(m);
    }
    float preview_fraction=0;
    U32 preview_owner=0;
    std::array<float,4> remainder{};
    std::int64_t frame_us=0,landing_start_us=0;
    bool landing_clock=false;
    std::array<float,2> save_focus{},death_focus{};
    template<class M> void UpdateStoneFocus(M& m,float dt) {
        const bool save=fast && SaveMenu::Active(m);
        const auto owner=DeathMenu::Controller(m);
        const auto state=owner?(m.Read(owner+8).value_or(0)&255):0;
        const bool death=state>=3 && state<=15 && DeathMenu::Drawable(m,owner);
        if(!save && !death && save_focus==std::array<float,2>{} && death_focus==std::array<float,2>{})return;
        const auto settings=FileSelect::GetStoneFocusSettings();
        unsigned save_part=SaveMenu::Count,death_part=SaveMenu::Count;
        if(save && SaveMenu::CurrentInputPage(m)==SaveMenu::InputPage::Save)
            save_part=SaveMenu::SelectedSaveControl(m);
        if(death && DeathMenu::Selectable(state)) {
            const auto choice=m.Read(owner+0x10).value_or(2);
            if(choice<2)death_part=choice==0?SaveMenu::Save:SaveMenu::DontSave;
        }
        const auto scales=[&](auto& amount,unsigned part,bool active) {
            const auto eased=StoneFocus::Advance(amount,part,{active && settings.enabled,settings.seconds},dt);
            return std::array{StoneFocus::Scale(eased[0]),StoneFocus::Scale(eased[1])};
        };
        DeathMenu::focus_scale=scales(death_focus,death_part,death);
        const auto scales_for_save=scales(save_focus,save_part,save);
        std::scoped_lock lock{SaveMenu::mutex};
        SaveMenu::focus_scale=scales_for_save;
    }
    float LandingFrame() const {
        // Native setup displays the unexpanded copy for one 30 Hz tick,
        // then samples 0..5 over six ticks. Preserve that initial hold too.
        // Microsecond timestamp rounding must not turn an exact pixel into
        // e.g. 47.9999 before the native float-to-integer conversion.
        const float ticks=std::round(float(frame_us-landing_start_us)*.03f)/1000.f;
        return std::clamp(ticks-1.f,0.f,5.f);
    }

    template<class M,class R,class F>
    void HandleSave(M& m,R& r,F& f,U32& cpsr,unsigned site) {
        const auto& s=SaveSites[site];
        const bool active=fast && SaveMenu::Active(m);
        if(s.code.instruction==0xeeb80ac0) {
            const float value=float(std::bit_cast<std::int32_t>(f[0]));
            f[0]=std::bit_cast<U32>(active?(value+s.origin)*.5f:value);
            if(active && m.Read(SaveMenu::Owner+0x28)==std::optional<U32>{2}) {
                // Hold the prompt at rest. Button slide offsets remain native
                // so parked label variants stay hidden after the transition;
                // fresh vertex uploads replace only their visible motion.
                switch(site) {
                case 0: case 4: case 8:
                    f[0]=std::bit_cast<U32>(0.f);break;
                case 23:f[0]=std::bit_cast<U32>(-168.f);break;
                default:break;
                }
            }
        } else {
            const U32 limit=s.code.instruction&255; // Native CMP r0,#2 / #4.
            cpsr=Compare(cpsr,r[0],active?limit*2:limit);
            if(active && site==3 && m.Read(SaveMenu::Owner+0x28)==std::optional<U32>{2}) {
                // Construct the localized prompt on the first entrance frame,
                // not after the stones stop. Do not allocate it again at the end.
                if(m.Read(SaveMenu::Owner+0x1c).value_or(0)==0)cpsr=Compare(cpsr,8,8);
                else if(r[0]>=8)r[15]=0x439430;
            }
        }
    }

    template<class M,class R,class F>
    void Handle(M& m,R& r,F& f,U32& cpsr,unsigned site,std::int64_t now=0,
                std::optional<float> item_hop={}) {
        if(site==47) {
            // State 20 waits four ticks for HUD offsets before it opens Map.
            // Finish the remaining native steps in this update, then let the
            // controller start the page over the frame pinned on the press.
            if(!r[0] && r[5]==0x50af34 && m.Read(r[5]+0x34)==20) {
                const auto step=m.Read(r[5]+0x5c).value_or(0);
                if(step==1)++PauseMenu::map_open_sequence;
                if(step>=1 && step<=3)r[15]=0x42f078;
            }
            return; // Displaced NOP preserves the native comparison flags.
        }
        if(site==43 || site==44) {
            if(site==43)m.Write(r[4]+0x24,r[0]); // Displaced STR.
            else r[15]=0x43ac70; // Displaced branch to dispatcher epilogue.
            if(r[4]!=SaveMenu::Owner || m.Read(r[4]+0x28)!=2)return;
            const auto state=m.Read(r[4]+0x24);
            if(state!=14 && !(site==43 && state==2))return;
            // Back or Continue just committed. Call the same sound routine
            // and arguments used by 2fd84c(0,1), leaving its mode change for
            // the native cleanup frame. The dispatcher saved LR on entry.
            r[0]=0x01000486;r[1]=0;r[2]=4;r[3]=0x54ac20;
            m.Write(r[13],r[3]);m.Write(r[13]+4,0x54ac24);
            r[14]=0x43ac70;r[15]=0x37547c;
            return;
        }
        if(site==45 || site==46) {
            const auto closing_state=site==45?2u:14u;
            r[1]=(r[5]==SaveMenu::Owner && m.Read(r[5]+0x28)==2 &&
                  m.Read(r[5]+0x24)==closing_state)?0:1;
            return;
        }
        if(site==41) {
            // The native checks before and after this branch still guard scene
            // changes, dialogue, etc. Only an explicit opening request may
            // interrupt meter initialization; leave the magic state untouched.
            if((cpsr&(1u<<30)) && !Interpolation::PauseInputPending(Interpolation::guest_frames.load()))
                r[15]=0x42e164;
            return;
        }
        if(site==40 || site==42) {
            // The top-level play loop still polls input and draws the menu.
            if(resume_update_pending && m.Read(PauseMenu::UI+0xc)==r[0] &&
               !PauseMenu::Active(m) && !GameplaySave(m,r[0])) {
                // Draw the retained worlds without moving the simulation farther
                // ahead. The native frame loop still polls input and draws the HUD.
                const bool same=SamePausedGame(m,r[0]);
                const bool waiting=same && Interpolation::ResumeNeedsWorldHold(Interpolation::guest_frames.load());
                if(same && (!resume_hold_started || waiting)) {
                    r[15]=Sites[site].pc+8;
                    resume_hold_started=true;
                }
                resume_update_pending=waiting;
            }
            return;
        }
        if(site==38) {
            // Both remaining buttons are on row zero. Recover old states
            // with Options focused, then continue with the normal hit tests.
            if(m.Read(r[4]+0x38)!=0)m.Write(r[4]+0x38,0);
            r[15]=0x4395e8;
            return;
        }
        if(site==39) {r[3]=0;r[15]=0x439720;return;} // B / Start still close the menu.
        if(site==37) {
            m.Write(r[4]+0x80,r[6]); // Displaced STR.
            landing_clock=fast && r[4]==0x5066f8 && frame_us>0;
            landing_start_us=frame_us;
            return;
        }
        if(site==35 || site==36) {
            const bool boss=boss_fast && r[5]==BossChallenge::Owner;
            const bool z=(cpsr&0x40000000)!=0;
            const bool n=(cpsr&0x80000000)!=0,v=(cpsr&0x10000000)!=0;
            if((site==35 && !z) || (site==36 && (z || n!=v)))
                r[0]=site==35?(boss?24:12):(boss?7:3);
            return;
        }
        if(site==0)selection.Track(m,now);
        if(site==34){selection.Apply(m,r,now,item_hop);return;}
        const bool custom_options=SaveMenu::on_top.load() && SaveMenu::OptionsActive(m);
        if(site==30) {
            r[3]=0;
            if(custom_options) {r[0]=0;r[10]=4;r[15]=0x43b244;}
            return;
        }
        if(site==31) {
            cpsr=Compare(cpsr,r[0],2);
            if(custom_options && r[0]>=2)r[15]=0x43bbe4;
            return;
        }
        if(site==32) {r[0]=custom_options?4:m.Read(r[5]+0x30).value_or(0);return;} // Native OK tail keeps changed settings.
        if(site==33) {if(custom_options)SaveMenu::returning_from_options=true;r[0]=1;return;}
        if(site==29) {
            // Displaced TST r0,#1 preserves carry/overflow and clears N.
            const bool back=(r[0]&2) && r[4]==SaveMenu::Owner &&
                m.Read(SaveMenu::Owner+0x28)==2 && m.Read(SaveMenu::Owner+0x24)==11;
            cpsr=(cpsr&~0xc0000000u)|((back || (r[0]&1))?0:0x40000000u);
            if(back) {
                // Same native Continue tail as A on the right stone. Never
                // activate Quit merely because it was highlighted when B hit.
                r[0]=14;r[15]=0x43a674;
            }
            return;
        }
        if(site==0) {
            const float dt=frame_us>0 && now>=frame_us?std::min(.3f,float(now-frame_us)/1e6f):1.f/60;
            frame_us=now;
            if(!PauseMenu::Active(m) || now<landing_start_us ||
               m.Read(0x5066f8+0x34)!=std::optional<U32>{11})landing_clock=false;
            // Latch once: closing the menu during this frame must not change
            // the matching swap's accounting. File select has its own clocks.
            fast=r[5]==Renderer && PauseMenu::Active(m);
            bool save=false;
            resume_single_tick=false;
            if(r[5]==Renderer) {
                const auto play=m.Read(PauseMenu::UI+0xc).value_or(0);
                save=GameplaySave(m,play);
                const bool paused=fast || save;
                if(paused) {
                    paused_play=SaveMenu::Quitting(m)?0:play;
                    paused_scene_id=m.Read(play+0x104).value_or(~0u);
                    resume_update_pending=paused_play!=0;
                    resume_hold_started=false;
                }
                // Play_Update can occur on either side of this frame-accounting
                // hook. Use the current scene and transition flags for the handoff.
                if(paused || Interpolation::native_pause_active.load())
                    Interpolation::NativePauseActive(paused,paused || SamePausedGame(m,play));
                // The final retained world already brings the first live midpoint
                // in one vblank later. Give that live draw both vblanks so its
                // native image and the next midpoint each have a display slot.
                if(!paused && resume_update_pending && SamePausedGame(m,play))
                    resume_single_tick=Interpolation::ScheduleResumeTick(Interpolation::guest_frames.load());
                if(!paused && !resume_update_pending)paused_play=0;
            }
            boss_fast=r[5]==Renderer && BossSelector(m);
            const bool was_death=death_fast;
            death_fast=r[5]==Renderer && DeathMenu::CodeMatches(m) && DeathMenu::FastPresentation(m);
            death_half=death_fast && was_death && !death_half;
            DeathMenu::half_frame=death_fast;DeathMenu::extra_frame=death_half;
            SaveMenu::animate=fast;
            if(r[5]==Renderer)UpdateStoneFocus(m,dt);
            if(!SaveMenu::Active(m) || (m.Read(SaveMenu::Owner+0x28)==2 &&
               m.Read(SaveMenu::Owner+0x24)==1))SaveMenu::returning_from_options=false;
            const bool keyboard=r[5]==Renderer && FileSelect::NameActive(m);
            file.Frame(r[5]==Renderer && (keyboard || FileSelect::Active(m)) && FileSelectTiming::CodeMatches(m));
            using Interpolation::MenuPage;
            Interpolation::menu_page=file.active?(keyboard?MenuPage::NameEntry:MenuPage::FileSelect):
                death_fast?MenuPage::Death:save?MenuPage::Save:fast?PauseMenu::PresentationPage(m):MenuPage::None;
            if(!fast) {preview_fraction=0;preview_owner=0;remainder={};}
            if(m.Read(0x5066f8+0x34)!=std::optional<U32>{9})remainder={};
            r[0]+=(fast || death_fast || file.active || boss_fast || resume_single_tick)?1:2;
        } else if(site==28) {
            r[0]=fast && SaveMenu::Active(m) && m.Read(SaveMenu::Owner+0x2c).value_or(8)<8?0:1;
        } else if(site==1) {
            r[1]+=((fast || death_fast || file.active || boss_fast || resume_single_tick) && r[4]==Renderer)?1:2;
        } else if(site==2) {
            if(preview_owner!=r[4]) {preview_owner=r[4];preview_fraction=0;}
            const float angle=float(std::bit_cast<std::int32_t>(f[0]));
            f[0]=std::bit_cast<U32>(angle+(fast?preview_fraction:0.f));
        } else if(site==3) {
            // Carry fractional degrees into the next native matrix. Changing
            // speed changes the increment, never the current orientation.
            if(fast) {
                preview_fraction+=.5f*PauseMenu::PreviewRotationSpeed(PauseMenu::GetLayout().preview_rotation_speed);
                const auto whole=unsigned(preview_fraction);
                r[0]+=whole;preview_fraction-=float(whole);
            } else {++r[0];preview_fraction=0;}
        } else if(site>=4 && site<=7) {
            const auto delta=std::bit_cast<std::int32_t>(r[1]);
            r[1]+=r[1]>>31; // Original signed divide rounding correction.
            if(fast) {
                auto& residual=remainder[site-4];
                const float step=float(delta)*.2928932188134524f+residual;
                const auto whole=static_cast<std::int32_t>(step);
                residual=step-float(whole);
                r[0]+=whole;
                r[15]=Sites[site].pc+8; // Replaces the following native half-step too.
            }
        } else if(site>=8 && site<=13) {
            const unsigned reg=site<=9?0:site<=11?2:1;
            constexpr std::array<U32,6> normal{4,6,12,3,12,3};
            constexpr std::array<U32,6> twice{10,12,24,6,24,6};
            // Flight exits after old count > 4 (six updates): > 10 gives twelve.
            cpsr=Compare(cpsr,r[reg],(fast || (site>=10 && file.active))?twice[site-8]:normal[site-8]);
            // B during assignment can skip the tail of the flight and the
            // landing flash. Take the normal commit and both glow cleanup paths.
            const U32 exit_play=PauseMenu::menu_input.equip_exit_play;
            if(site<=9 && exit_play && r[4]==0x5066f8 && m.Read(PauseMenu::UI+0xc)==exit_play) {
                if(site==8) {
                    // Four native half-steps (eight at 60 Hz) cover 94% of the trip.
                    cpsr=Compare(cpsr,r[0],fast?6:2);
                } else {
                    r[0]=fast?12:6;
                    cpsr=Compare(cpsr,r[0],r[0]);
                }
            } else if(site==9 && fast && landing_clock) {
                // Use emulated time, not the number of calls to the menu
                // dispatcher. Duplicate updates cannot shorten the pulse.
                cpsr=Compare(cpsr,frame_us-landing_start_us>=200000?12:0,12);
            }
        } else if(site>=14 && site<=27) {
            // VCVT.F32.S32: use half-frame units for the native glow opacity,
            // dimensions and offsets, including both swapped-item effects.
            const U32 word=Sites[site].instruction;
            const unsigned dst=((word>>12)&15)*2+((word>>22)&1);
            const unsigned src=(word&15)*2+((word>>5)&1);
            const float value=float(std::bit_cast<std::int32_t>(f[src]));
            float sample=value*(fast?.5f:1.f);
            if(fast && landing_clock) {
                const float factor=(site==16 || site==17 || site==20 || site==21)?6.f:
                    site>=18?3.f:1.f;
                sample=(site>=24?6.f:LandingFrame())*factor;
            }
            f[dst]=std::bit_cast<U32>(sample);
        }
    }
};
}
