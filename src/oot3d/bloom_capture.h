// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>

namespace OOT3D::BloomCapture {
using Millis = std::int64_t;
constexpr Millis Delay = 3000, Duration = 10000;
inline std::atomic<Millis> start{};
inline Millis Now() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count();
}
inline void Arm() { start.store(Now()+Delay); }
inline Millis Session() {
    auto id=start.load();
    if(!id)return 0;
    const auto elapsed=Now()-id;
    if(elapsed>=Duration)start.compare_exchange_strong(id,0);
    return elapsed>=0 && elapsed<Duration?id:0;
}
}
