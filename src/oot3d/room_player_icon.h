// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/pause_prompts.h"

namespace OOT3D::RoomPlayerIcon {
constexpr unsigned Width=512,Height=256,Format=13; // Native ETC1A4 dungeon map atlas.
using Geometry=PausePrompts::QuadGeometry<1>;

inline Geometry Portrait(float x,float y,float size,float alpha) {
    Geometry g;
    // Link occupies [496,512) x [88,104) from the top of the atlas.
    // Sample texel centers so filtering cannot pick up the adjacent map icons.
    g.Add(x,y,size,size,496.5f/Width,1-88.5f/Height,511.5f/Width,1-103.5f/Height);
    for(unsigned v=0;v<4;++v)g.colors[v*4+3]=alpha;
    return g;
}
}
