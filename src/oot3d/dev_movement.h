// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <bit>
#include "oot3d/dpad_input.h"
#include "oot3d/ocarina_input.h"

namespace OOT3D::DevMovement {
using TitleScreen::U32;
inline std::atomic<bool> fast_run{false}, moon_jump{false};
inline std::atomic<U32> jumping_player{0};
inline bool consume_a = false; // HID thread, until A is released.

// Immediately after the vanilla speed load (or the randomizer speed multiplier)
// and before native velocity, gravity and collision are applied.
constexpr TitleScreen::Site SpeedStore{0x251d38, 0xed840a1b, 0xe1d702b0};
constexpr U32 SVC = 0xfffdf0;
inline U32 Instruction(U32 pc, U32 word) {
    return pc == SpeedStore.pc && word == SpeedStore.instruction ? 0xef000000 | SVC : word;
}

template<class M> bool Controllable(M& m, U32 player, bool jumping = false) {
    if (!TitleScreen::Pointer(player, 0x1750) || !DPad::Gameplay(m))
        return false;
    const U32 play = m.Read(PauseMenu::UI + 0xc).value_or(0);
    const auto flags = m.Read(player + 0x1710);
    // Holding L sets parallel targeting or actor lock-on during ordinary gameplay.
    constexpr U32 targeting = 0x00038010;
    const U32 blocked = jumping ? (0x20938630 & ~targeting) : 0x20938630;
    return DPad::Player(m, play) == player && flags && !(*flags & blocked) &&
           DPad::Byte(m, player + 0x1749) == 0;
}

template<class M> void Poll(M& m, U32& buttons, U32 play, bool live) {
    constexpr U32 A = 1, L = 1u << 9;
    U32 player = 0;
    if (live && moon_jump && (buttons & (L | A)) == (L | A) &&
        m.Read(SpeedStore.pc) == SpeedStore.instruction &&
        m.Read(SpeedStore.pc + 4) == SpeedStore.following &&
        TitleScreen::Pointer(play, 0x440)) {
        const U32 candidate = DPad::Player(m, play);
        if (Controllable(m, candidate, true) && Ocarina::State(m) == 0)
            player = candidate;
    }
    if (jumping_player.load() != player)
        jumping_player = player;
    consume_a = live && (buttons & A) && (player || consume_a);
    if (consume_a)
        buttons &= ~A;
}

template<class M> void StoreSpeed(M& m, U32 player, U32 speed, bool live) {
    constexpr U32 RunningAction = 0x4ba378;
    const bool jump = moon_jump && jumping_player.load() == player;
    if (live && (jump || fast_run) && Controllable(m, player, jump)) {
        if (fast_run && m.Read(player + 0x1708) == RunningAction)
            speed = std::bit_cast<U32>(std::bit_cast<float>(speed) * 4.0f);
        if (jump)
            m.Write(player + 0x64, std::bit_cast<U32>(12.0f));
    }
    m.Write(player + 0x6c, speed); // Displaced VSTR s0, [r4, #0x6c].
}
} // namespace OOT3D::DevMovement
