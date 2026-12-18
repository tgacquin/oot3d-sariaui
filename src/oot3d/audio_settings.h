// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <atomic>

namespace OOT3D::AudioSettings {
inline std::atomic<bool> mute_music{false},dirty{false};
// The render thread requests volume changes; Qt applies/saves the setting.
inline std::atomic<bool> short_menu_sounds{false};
// Only redirect playback after LayeredFS installed the extra system cues.
inline std::atomic<bool> short_menu_cues_ready{false};
constexpr unsigned ShortOpen=0x010004de,ShortClose=0x010004df;
inline std::atomic<int> volume{100},requested_volume{-1};
}
