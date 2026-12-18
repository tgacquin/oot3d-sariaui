// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <span>
#include <vector>

namespace OOT3D::GanondorfCape {
// Both castle captures submit the 12 by 12 simulated cloth grid as 121
// pairs of triangles. Consecutive cells in each strand share two vertices.
constexpr unsigned Vertices=11*11*6;
using Point=std::array<float,3>;
inline bool Grid(std::span<const Point> points,std::span<const std::uint32_t> order) {
    if (order.size()!=Vertices || points.empty() || points.size()>Vertices) return false;
    for (auto i : order) if (i>=points.size()) return false;
    const auto at=[&](unsigned i)->const Point& {return points[order[i]];};
    for (unsigned q=0;q<121;++q) {
        const unsigned i=q*6;
        if (at(i)!=at(i+3) || at(i+2)!=at(i+4)) return false;
        if (q%11 && (at(i)!=at(i-5) || at(i+5)!=at(i-4))) return false;
    }
    return true;
}
struct Context {
    std::uint64_t epoch, texture;
    std::uint32_t owner, cut;
    bool operator==(const Context&) const=default;
};
struct History {
    std::vector<Point> last;
    std::vector<std::uint32_t> order;
    std::uint64_t last_frame{};
    Context context{};
    bool Sample(std::vector<Point>& points,std::span<const std::uint32_t> indices,
                Context now,std::uint64_t frame,float phase) {
        if (!Grid(points,indices)) {last.clear();return false;}
        for (const auto& p : points) for (float v : p) if (!std::isfinite(v)) {last.clear();return false;}
        const bool adjacent=now==context && last_frame+1==frame && last.size()==points.size() &&
            std::equal(indices.begin(),indices.end(),order.begin(),order.end());
        order.assign(indices.begin(),indices.end());
        last_frame=frame;context=now;
        if (!adjacent) {last=points;return false;}
        for (unsigned i=0;i<points.size();++i) {
            const auto native=points[i];
            for (unsigned c=0;c<3;++c) points[i][c]=std::lerp(last[i][c],native[c],phase);
            last[i]=native;
        }
        return true;
    }
};
}
