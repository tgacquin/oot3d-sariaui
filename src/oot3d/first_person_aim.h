// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <bit>
#include <cmath>
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

namespace OOT3D::FirstPersonAim {
using U32 = std::uint32_t;
inline std::atomic<float> sensitivity{1.f};
constexpr float StockSmoothing = 50.f;
inline std::atomic<float> acceleration{StockSmoothing}, deceleration{StockSmoothing}, mouse_sensitivity{1.f};
inline std::atomic<bool> mouse_enabled{false};
inline std::atomic<std::int64_t> last_aim_us{-1};
constexpr std::int64_t SessionGapUs = 65'000;

// The desktop event loop produces relative counts. Take both axes together once per aim update.
struct MouseInput {
    std::mutex mutex;
    std::array<double, 2> counts{};
    bool captured{};
    void Capture(bool on) {
        std::scoped_lock lock(mutex);
        captured = on;
        counts = {};
    }
    void Move(double x, double y) {
        std::scoped_lock lock(mutex);
        if (captured) { counts[0] += y; counts[1] -= x; }
    }
    std::array<double, 2> Take() {
        std::scoped_lock lock(mutex);
        return std::exchange(counts, {});
    }
};
inline MouseInput mouse;
constexpr U32 FirstSVC = 0xfffe00;
// Below stock, shorten the three-sample Circle Pad average as the axis moves
// toward or away from neutral. A held position always has the original gain.
inline std::int16_t CirclePadSample(std::int16_t latest, std::int16_t average, float rise, float fall) {
    const bool pushing = latest * average < 0 || std::abs(latest) > std::abs(average);
    const float weight = std::min((pushing ? rise : fall) / StockSmoothing, 1.f);
    return static_cast<std::int16_t>(std::lround(std::lerp(float(latest), float(average), weight)));
}


inline std::atomic<bool> shoulder_fire{false};
inline std::atomic<std::int64_t> last_mouse_tick{-1};
inline std::int64_t WallTime() {
    return std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
struct Site {U32 pc,word,next;};
enum Step : unsigned {Pitch, Yaw, GyroIdle, PitchInput, YawInput};
constexpr std::array<Site,5> Sites{{
    {0x2c0400,0xe0000091,0xe1d414f8}, // Signed pitch step, before the native clamp.
    {0x2c04d0,0xe0000091,0xe1d41bfe}, // Signed yaw step.
    {0x2c0544,0x0a000071,0xe59b09c8}, // Refresh gyro origin when turning manually.
    {0x2c03a4,0xed900a0b,0xe59f0338}, // VLDR s0, [pad, #0x2c].
    {0x2c0490,0xed900a0a,0xe3a000c8}, // VLDR s0, [pad, #0x28].
}};
inline U32 Instruction(U32 pc,U32 word) {
    for(unsigned i=0;i<Sites.size();++i)
        if(pc==Sites[i].pc && word==Sites[i].word)return 0xef000000|(FirstSVC+i);
    return word;
}
template<class M> bool CodeMatches(M& m) {
    for(const auto& site:Sites)if(m.Read(site.pc)!=site.word || m.Read(site.pc+4)!=site.next)return false;
    return m.Read(0x2c06f0)==std::bit_cast<U32>(725.f) && m.Read(0x2c0708)==std::bit_cast<U32>(-715.f);
}
// The player's input record contains the current X/Y at +0x20/+0x24
// and the game's smoothed X/Y eight bytes later. The native aim curve
// truncates each axis before applying sensitivity and pitch inversion.
template<class Read> U32 ReadAimAxis(unsigned step,U32 pad,bool live,Read read) {
    const U32 axis=pad+(step==PitchInput?0x24:0x20);
    const U32 filtered_bits=read(axis+8);
    const float rise=acceleration.load(),fall=deceleration.load();
    if(!live || (rise>=StockSmoothing && fall>=StockSmoothing))return filtered_bits;
    const U32 raw_bits=read(axis);
    const float raw=std::bit_cast<float>(raw_bits),filtered=std::bit_cast<float>(filtered_bits);
    const float demand=std::trunc(raw),speed=std::trunc(filtered);
    const bool pushing=demand*speed<0 || std::abs(demand)>std::abs(speed);
    const float smoothing=pushing?rise:fall;
    if(smoothing>=StockSmoothing)return filtered_bits;
    if(smoothing==0)return raw_bits;
    return std::bit_cast<U32>(std::lerp(raw,filtered,smoothing/StockSmoothing));
}

struct State {
    U32 actor{};
    std::int64_t last=-1;
    std::array<float,2> velocity{};
    std::array<double,2> fraction{};
    std::array<int,2> mouse_step{};
    std::array<float,2> right_stick{};
    bool manual{};
    template<class Read,class Sample> U32 ReadAxis(unsigned step,U32 pad,bool live,Read read,Sample sample) {
        // Pitch runs first. Use one stick for the whole turn, even if HID polls
        // between the two loads. Keep movement and menu input untouched.
        if(step==PitchInput)right_stick=live?sample():std::array<float,2>{};
        if(!live || right_stick==std::array<float,2>{})return ReadAimAxis(step,pad,live,read);
        // The native Circle Pad conversion rounds each axis to +/-62 units.
        return std::bit_cast<U32>(std::round(right_stick[step==PitchInput?1:0]*62.f));
    }

    float Stick(unsigned axis, float target) {
        auto& speed = velocity[axis];
        const float smoothing = (speed * target < 0 || std::abs(target) > std::abs(speed))
                                    ? acceleration.load() : deceleration.load();
        if (smoothing <= StockSmoothing) return speed = target;
        const float time = (smoothing - StockSmoothing) / StockSmoothing;
        // Match the free-camera sliders' six half-lives over the selected time at 30 Hz.
        speed += (target - speed) * -std::expm1(-std::log(64.f) / (30.f * time));
        if (std::abs(target - speed) < .01f) speed = target;
        return std::round(speed);
    }


    template<class R> void Apply(unsigned axis,R& r,std::int64_t now,bool live) {
        if(axis==GyroIdle) {
            if(!r[0] || (manual && actor==r[4] && now>=last && now-last<2000))r[15]=0x2c0710;
            manual=false;
            return;
        }
        const int native=std::bit_cast<std::int32_t>(U32(r[0]*r[1]));
        if(!live) {r[0]=static_cast<U32>(native);last=-1;manual=false;return;}
        if(axis==Pitch) {
            const bool continuous=actor==r[4] && last>=0 && now>=last && now-last<=SessionGapUs;
            actor=r[4];last=now;last_aim_us=now;manual=false;mouse_step={};
            if(!continuous)velocity={};
            if(mouse_enabled) {
                last_mouse_tick=WallTime();
                const auto counts=mouse.Take();
                if(!continuous)fraction={};
                else for(unsigned i=0;i<2;++i) {
                    const double angle=counts[i]*(65536.0/360.0*.075)*mouse_sensitivity.load()+fraction[i];
                    const auto whole=std::round(angle);
                    fraction[i]=angle-whole;
                    mouse_step[i]=int(std::clamp(whole,-16383.,16383.));
                }
            } else fraction={};
        }
        const int delta=int(Stick(axis,native*sensitivity.load()))+mouse_step[axis];
        // The game's gyro idle check only knows about the physical Circle Pad.
        manual|=delta!=native || (native!=0 && right_stick!=std::array<float,2>{});
        r[0]=static_cast<U32>(delta);
    }
};
}
