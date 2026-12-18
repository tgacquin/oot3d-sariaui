// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include "oot3d/interpolation_math.h"
#include "oot3d/interpolation_rate.h"
#include <map>

namespace OOT3D::Interpolation::MirrorShield {
// The room shader projects the same clamped texture onto opaque and
// translucent receivers. Their base textures and mesh IDs vary.
template<class Regs> bool Candidate(const Regs& r) {
    const auto& t=r.texturing;
    return t.main_config.texture1_enable && t.main_config.texture0_enable && !t.main_config.texture2_enable &&
        t.texture1.width==64 && t.texture1.height==64 && unsigned(t.texture1_format.Value())==3 &&
        unsigned(t.texture1.wrap_s.Value())==0 && unsigned(t.texture1.wrap_t.Value())==0 &&
        unsigned(r.pipeline.triangle_topology.Value())==3 && r.framebuffer.output_merger.depth_test_enable &&
        t.tev_stage0.sources_raw==0x0e300e30 && t.tev_stage0.ops_raw==0x10001 && t.tev_stage0.scales_raw==1 &&
        t.tev_stage1.sources_raw==0x0e1f0fe4 && t.tev_stage1.modifiers_raw==32 && t.tev_stage1.ops_raw==8;
}

inline constexpr unsigned FirstRow=14;
inline constexpr double Scale=.03;
using Key=std::array<unsigned,5>; // projected texture, generation, scene, camera owner, cut
struct Sample {
    Math::Matrix projection=Math::Identity();
    float intensity{};
};
class History {
    struct Entry {
        std::uint64_t frame;
        Sample current;
        Math::Matrix pose;
        std::optional<Sample> blended;
    };
    std::map<Key,Entry> entries;
public:
    std::optional<Sample> Apply(std::uint64_t next,Key id,const Sample& now) {
        // Share one result across every piece of the wall in this replay slot.
        const auto it=entries.find(id);
        if(it!=entries.end() && it->second.frame==next) {
            const auto& e=it->second;
            if(now.projection==e.current.projection && now.intensity==e.current.intensity)return e.blended;
            return {};
        }
        // f14..16 map world positions into shield space. Interpolate the
        // projector in world space to keep its origin fixed as Link turns.
        auto normalized=now.projection;
        for(unsigned r=0;r<3;++r)for(double& v:normalized[r])v/=Scale;
        const auto world=Math::InverseCamera(normalized);
        // Other draws bind this material with an identity texture matrix.
        // They must not consume or overwrite the active projector.
        if(!world)return {};
        std::optional<Sample> blended;
        if(it!=entries.end() && next==it->second.frame+1 && sample_fraction<1.f) {
            const auto& old=it->second;
            double distance2=0;
            for(unsigned r=0;r<3;++r) {
                const double delta=(*world)[r][3]-old.pose[r][3];
                distance2+=delta*delta;
            }
            if(distance2<=64*64) {
                auto projection=Math::InverseRigid(Math::Blend(old.pose,*world,sample_fraction));
                for(unsigned r=0;r<3;++r)for(double& v:projection[r])v*=Scale;
                blended=Sample{projection,SampleMix(old.current.intensity,now.intensity)};
            }
        }
        std::erase_if(entries,[next](const auto& entry){
            return entry.second.frame>next || next-entry.second.frame>1;
        });
        if(entries.size()<16 || entries.contains(id))entries[id]={next,now,*world,blended};
        return blended;
    }
};
}
