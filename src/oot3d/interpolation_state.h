// Adapted from DekUI's emulator-side presentation pipeline.
// Copyright 2026 MM3D presentation contributors
// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include "oot3d/interpolation_rate.h"
#include <cstdint>
#include <deque>
#include <mutex>
#include <memory>
#include <optional>
#include "oot3d/interpolation_math.h"
namespace OOT3D::Interpolation {
using Math::Matrix;
inline std::atomic<bool> enabled{true}, preview{false}, present_60{true}, cpu_vertices{false};
inline std::atomic<bool> settings_dirty{false};
inline std::atomic<float> phase{.5f},distance_limit{250},angle_limit{45};
inline std::atomic<unsigned> generation{0},samples{0},pairs{0},applied{0},rejected{0};
inline std::atomic<unsigned> replayed_draws{0},presented_pairs{0},fallback_frames{0};
enum class ReplayFailure {None,Sample,CameraMismatch,History,LensCut,CameraCut,DrawLens,DrawCamera,
                          Target,Draw,Viewport,Cpu,Layer,Count};
inline constexpr std::array ReplayFailureNames{"None","Missing/stale camera sample","Camera mismatch",
    "Waiting for history","Lens cut","Camera cut","Different draw lens","Different draw camera",
    "Different render target","Draw failure","Viewport","CPU replay","Replay layer"};
inline std::atomic<ReplayFailure> last_failure{ReplayFailure::None};
enum class CaptureResult {Off,WorldInactive,OtherView,ReadFailure,InvalidTransform,Ready};
inline constexpr std::array CaptureResultNames{"Off","World/menu gate","Other View or viewport bounds",
    "Unreadable view matrix","Invalid view transform","Captured world camera"};
inline std::atomic<CaptureResult> capture_result{CaptureResult::Off};
inline std::atomic<unsigned> native_lens_draws{0},warped_lens_draws{0},attached_view_draws{0};
// Count the first failure per guest frame, not every subsequent draw. This
// distinguishes unavailable scene history from renderer/projection failures.
inline std::array<std::atomic<unsigned>,unsigned(ReplayFailure::Count)> replay_failures{};
inline std::atomic<std::uint64_t> guest_frames{0};
// The touch shortcut can take two gameplay swaps before the menu draw.
// The first menu image can share a guest frame number with the preceding gameplay swap.
inline std::atomic<std::uint64_t> pause_hold_through{0};
// Presentation and HID run on different threads. The token pins the exact
// pre-HUD image belonging to the native or interpolated sample on screen.
using PauseScene = std::shared_ptr<const unsigned>;
// The guest double-buffers its LCD output. Keep each buffer's scene with
// its pixels until the game actually overwrites that transfer destination.
struct PauseDisplaySample {
    bool menu{};
    PauseScene scene;
    bool resumed{}; // World restored before this sample's own HUD draws.
    std::uint64_t draw_frame{};
    bool interpolated{};
    bool gameplay_60hz{}; // Selected output cadence on the presenting window.
    PauseScene opening_midpoint{}; // Same draw as the native LCD transfer.
};
class PauseDisplayBuffers {
    struct Entry { std::uint32_t address{}; PauseDisplaySample sample; };
    std::array<Entry,4> buffers{}; // Two LCD buffers per eye.
    unsigned next{};
public:
    void Transfer(std::uint32_t address,std::optional<PauseDisplaySample> sample) {
        if (!address) return;
        auto it=std::find_if(buffers.begin(),buffers.end(),[&](const Entry& e){return e.address==address;});
        if (it!=buffers.end()) *it=sample?Entry{address,*sample}:Entry{};
        else if (sample) {
            buffers[next]={address,*sample};
            next=(next+1)%buffers.size();
        }
    }
    std::optional<PauseDisplaySample> Read(std::uint32_t address) const {
        if (address)
            for (const auto& entry:buffers)
                if (entry.address==address) return entry.sample;
        return {};
    }
};
inline std::mutex pause_scene_mutex;
inline PauseScene displayed_scene, paused_scene, resume_scene;
inline std::uint64_t resume_frame=0, resume_draw_frame=0;
inline bool resume_presented=false;
// Gameplay samples already in flight when the presenter freezes. Keep
// their clean worlds in order so unpausing can show the movement between the
// button press and the simulation's actual stop, with the returning HUD.
inline constexpr unsigned MaxOpeningFrames=4;
struct OpeningWorld {
    PauseScene scene;
    bool intermediate{};
};
inline std::deque<OpeningWorld> opening_frames;
inline std::uint64_t displayed_draw_frame=0, next_opening_frame=0, resume_deadline=0;
inline bool displayed_interpolated=false, displayed_at_60hz=false, collecting_opening=false;
inline bool resume_at_60hz=false;
inline std::atomic<std::uint64_t> single_tick_resume_draw{~std::uint64_t{}};
// Map can submit several LCD buffers during setup before drawing its backdrop.
inline std::optional<std::uint64_t> first_unready_menu_frame;
// The map header runs on the guest clock. Keep its first pose while the LCD
// still shows the pinned gameplay image.
inline std::atomic<bool> awaiting_menu_buffer{false};
inline void EndOpeningFrames() {
    awaiting_menu_buffer=false;
    opening_frames.clear();
    collecting_opening=false;
    first_unready_menu_frame.reset();
}
inline std::atomic<bool> native_pause_active{false};
inline void ResetPauseHold() {
    std::scoped_lock lock{pause_scene_mutex};
    pause_hold_through=0;
    single_tick_resume_draw=~std::uint64_t{};
    EndOpeningFrames();
    native_pause_active=false;
    resume_scene.reset();
    displayed_scene.reset();
    paused_scene.reset();
}
inline int BeginPauseHold(std::uint64_t frame) {
    std::scoped_lock lock{pause_scene_mutex};
    resume_scene.reset();
    paused_scene=displayed_scene;
    resume_at_60hz=displayed_at_60hz;
    EndOpeningFrames();
    collecting_opening=bool(paused_scene);
    awaiting_menu_buffer=collecting_opening;
    next_opening_frame=displayed_draw_frame+(displayed_interpolated?0:1);
    // Bound the hold if the game rejects the button during a transition.
    pause_hold_through=frame+2;
    return paused_scene ? static_cast<int>(*paused_scene) : -1;
}
// Start can be queued as a native tab touch. Continue holding its first
// sample while the touch is being delivered, including a repeated guest swap.
inline bool PauseInputPending(std::uint64_t frame) {
    const auto through=pause_hold_through.load();
    return through && frame<=through;
}
inline void ContinuePauseTouch(std::uint64_t frame) {
    if (PauseInputPending(frame)) pause_hold_through=frame+2;
}
inline void NativePauseActive(bool active,bool returning_to_play=true) {
    if (native_pause_active.load()==active) return;
    std::scoped_lock lock{pause_scene_mutex};
    if (active) {
        resume_scene.reset();
        // If a rejected input expired and a new native opening arrives,
        // use the frame now on screen. A live request keeps its original pin.
        if (!paused_scene || !PauseInputPending(guest_frames.load())) {
            paused_scene=displayed_scene;
            resume_at_60hz=displayed_at_60hz;
            EndOpeningFrames();
            awaiting_menu_buffer=bool(paused_scene);
        }
    } else {
        awaiting_menu_buffer=false;
        resume_scene=returning_to_play ? paused_scene : PauseScene{};
        collecting_opening=false;
        if (!resume_scene) opening_frames.clear();
        resume_frame=guest_frames.load();
        resume_deadline=resume_frame+4+opening_frames.size();
        resume_presented=false;
        paused_scene.reset();
        pause_hold_through=0;
    }
    native_pause_active=active;
}
inline bool HoldGameplayForPause(std::uint64_t frame, bool menu) {
    return !menu && (native_pause_active.load() || PauseInputPending(frame));
}
// Keep drawing while the presenter catches up. If a surface cannot be
// restored, the deadline releases gameplay without waiting for an acknowledgement.
inline bool ResumeNeedsWorldHold(std::uint64_t frame) {
    std::scoped_lock lock{pause_scene_mutex};
    if (native_pause_active.load()) return paused_scene!=nullptr;
    return resume_scene && frame>=resume_frame && frame<=resume_deadline &&
           (!resume_presented || !opening_frames.empty() || frame==resume_draw_frame);
}
// The returning HUD can draw over each retained world on a single vblank,
// including the pinned world for which there is no post-menu camera history.
inline bool ScheduleResumeTick(std::uint64_t frame) {
    std::scoped_lock lock{pause_scene_mutex};
    if (resume_at_60hz && (!enabled || !present_60 || TargetFPS()<60)) {
        resume_at_60hz=false;
        std::erase_if(opening_frames,[](const OpeningWorld& world){return world.intermediate;});
    }
    const bool single=resume_at_60hz && resume_scene &&
        frame>=resume_frame && frame<=resume_deadline &&
        (!resume_presented || !opening_frames.empty() || frame==resume_draw_frame);
    // Pose capture also needs to recognize the interval immediately after
    // the final retained draw, when simulation first advances again.
    if (single) single_tick_resume_draw=frame;
    return single;
}
inline bool PresentPauseScene(std::uint64_t frame, bool resized, PauseDisplaySample sample) {
    std::scoped_lock lock{pause_scene_mutex};
    if (resized) {
        resume_scene.reset();
        paused_scene.reset();
        EndOpeningFrames();
    }
    if (sample.menu) {
        collecting_opening=false;
        if (paused_scene && displayed_scene==paused_scene && sample.scene!=paused_scene &&
            (native_pause_active.load() || PauseInputPending(frame))) {
            if (!first_unready_menu_frame) first_unready_menu_frame=frame;
            // Preserve the visible press frame until the menu actually draws on
            // its pinned world. Bound the wait for unsupported render targets.
            if (frame>=*first_unready_menu_frame && frame-*first_unready_menu_frame<8) return true;
        }
        awaiting_menu_buffer=false;
    }
    if (!resized && HoldGameplayForPause(frame,sample.menu)) {
        if (collecting_opening && sample.scene && sample.draw_frame>=next_opening_frame &&
            opening_frames.size()<(resume_at_60hz ? 2*MaxOpeningFrames : MaxOpeningFrames)) {
            const auto append=[&](const PauseScene& scene,bool intermediate) {
                if (scene && scene!=paused_scene && (opening_frames.empty() || opening_frames.back().scene!=scene))
                    opening_frames.push_back({scene,intermediate});
            };
            if (resume_at_60hz) {
                next_opening_frame=sample.draw_frame;
                append(sample.interpolated ? sample.scene : sample.opening_midpoint,true);
            }
            if (!sample.interpolated) {
                append(sample.scene,false);
                next_opening_frame=sample.draw_frame+1;
            }
        }
        return true;
    }
    if (!sample.menu && resume_scene && !resume_presented) {
        if (frame>resume_deadline) {
            resume_scene.reset();
            EndOpeningFrames();
        }
        else if (frame>=resume_frame && sample.resumed && sample.scene==resume_scene)
            resume_presented=true;
        else return true; // The guest LCD can still point at the previous buffer.
    }
    displayed_draw_frame=sample.draw_frame;
    displayed_interpolated=sample.interpolated;
    displayed_at_60hz=sample.gameplay_60hz;
    displayed_scene=sample.menu ? PauseScene{} : std::move(sample.scene);
    return false;
}
inline PauseScene MenuBackdrop(std::uint64_t frame, MenuPage page) {
    std::scoped_lock lock{pause_scene_mutex};
    if (page==MenuPage::None) {
        if (paused_scene && !HoldGameplayForPause(frame,false)) {
            paused_scene.reset();
            EndOpeningFrames();
        }
        if (resume_scene && frame>=resume_frame) {
            // All interpolation slots for the same draw use the same world.
            if (frame>resume_deadline) {
                resume_scene.reset();
                EndOpeningFrames();
            } else if (resume_presented && frame!=resume_draw_frame) {
                resume_scene.reset();
                if (!opening_frames.empty()) {
                    resume_scene=std::move(opening_frames.front().scene);
                    opening_frames.pop_front();
                    resume_presented=false;
                }
            }
            resume_draw_frame=frame;
            return resume_scene;
        }
        return {};
    }
    return page==MenuPage::Items || page==MenuPage::Gear || page==MenuPage::Map ||
           page==MenuPage::Save ? paused_scene : PauseScene{};
}
inline std::atomic<std::int64_t> guest_time_us{0};
// Presentation fixes such as waterfall fog also need the scene when replay is off.
inline std::atomic<std::uint32_t> native_scene{~0u};
inline bool Replaying() {return enabled.load() && present_60.load();}
struct CameraSample {
    Matrix view{};
    std::uint32_t owner{},scene{};
    unsigned epoch{};
    std::int64_t time{};
    bool valid{};
    // The native View builds three lenses (scene, distant geometry, and the
    // fixed-FOV draw path) and a camera-relative view for foreground models.
    // Keep their identities instead of assuming every draw uses one lens.
    std::array<Matrix,3> projections{};
    bool projections_valid{};
    Matrix attached_view{};
    bool attached_valid{};
    // Shop buying cameras cut on entry/exit even below geometric cut limits.
    std::uint32_t cut_group{};
    // Exit-only cut policy: entering or remaining in first person still pairs.
    bool first_person{};
    float native_fov{};
    unsigned aim_mode{};
};
// Native camera modes: free look, adult aim (bow/hookshot), child aim
// (slingshot). Z aiming, hookshot travel and boomerang aim are third person.
inline bool FirstPersonMode(std::uint32_t mode) {
    return mode==6 || mode==7 || mode==11;
}
inline std::mutex camera_mutex;
inline CameraSample camera_sample;
inline void Publish(CameraSample value) {std::scoped_lock lock{camera_mutex};camera_sample=value;}
inline CameraSample CameraSnapshot() {std::scoped_lock lock{camera_mutex};return camera_sample;}
struct ReplayDiagnostic {
    Matrix camera{},projection{};
    CameraSample sample{};
    std::int64_t time{};
};
inline std::mutex diagnostic_mutex;
inline ReplayDiagnostic diagnostic;
inline void RecordDiagnostic(const Matrix& camera,const Matrix& projection,
                             const CameraSample& sample,std::int64_t time) {
    std::scoped_lock lock(diagnostic_mutex);diagnostic={camera,projection,sample,time};
}
inline ReplayDiagnostic DiagnosticSnapshot() {std::scoped_lock lock(diagnostic_mutex);return diagnostic;}
enum class Presentation { Native, Pair, Skip };
enum class ReplayStatus {Off,Settings,Waiting,Incomplete,Cadence,Active};
inline std::atomic<ReplayStatus> replay_status{ReplayStatus::Off};
class PresentationPacer {
    std::optional<std::int64_t> next;
    int rate=60;
public:
    static constexpr std::int64_t Period=16666667;
    std::int64_t Deadline(std::int64_t now,bool paired,int fps=60) {
        fps=std::clamp(fps,30,120);
        if(fps!=rate){next.reset();rate=fps;}
        const std::int64_t period=(1000000000LL+fps/2)/fps;
        if(!paired){next.reset();return now;}
        // Late frames resume immediately; adding a new buffer delay here creates
        // visible hitches and grows queue latency. Rebase to avoid rapid catch-up.
        if(!next || now-*next>=period/4)next=now;
        const auto deadline=*next;
        *next+=period;
        return deadline;
    }
};
class PresentationClock {
    std::optional<std::uint64_t> frame;
    std::int64_t time{};
    unsigned stable{};
    int source_rate{};
    bool paired{},last_resume_tick{};
    bool guest_timed{};
public:
    void Reset() { frame.reset();stable=0;paired=false;last_resume_tick=false;guest_timed=false; }
    Presentation Next(std::uint64_t next,std::int64_t now,bool eligible,
                      std::optional<std::int64_t> guest_ms=std::nullopt,int source_fps=30,
                      bool single_resume_tick=false) {
        if(source_rate!=source_fps) {Reset();source_rate=source_fps;}
        if(frame && *frame==next)return paired?Presentation::Skip:Presentation::Native;
        const auto timestamp=guest_ms.value_or(now);
        const auto elapsed=timestamp-time;
        const bool continuous=frame && next==*frame+1 && guest_timed==guest_ms.has_value() &&
            (source_fps==60 ? elapsed>=12 && elapsed<=23 : elapsed>=25 && elapsed<=50);
        // Cadence describes the guest frames, including frames whose private
        // replay is incomplete. A pause/menu transition can temporarily lose
        // its midpoint while continuing at 30 Hz; requiring two more eligible
        // frames afterward hides most of a short opening/closing animation.
        // Use completed-buffer emulated timestamps when available. Host waits
        // (notably the pause backdrop capture) do not change the game's rate.
        // Frame gaps, stalls and changes of source cadence restart the track.
        stable=continuous?std::min(stable+1,2u):0;
        // A confirmed one-vblank resume draw has already supplied a complete
        // world. Its immediate gameplay successor can use fresh replay history.
        if (last_resume_tick && frame && next==*frame+1 && guest_timed==guest_ms.has_value() &&
            elapsed>=12 && elapsed<=50 && source_fps==30)
            stable=2;
        last_resume_tick=single_resume_tick;
        frame=next;time=timestamp;guest_timed=guest_ms.has_value();
        paired=!single_resume_tick && eligible && stable>=(source_fps==60?1u:2u);
        return paired?Presentation::Pair:Presentation::Native;
    }
};
}
