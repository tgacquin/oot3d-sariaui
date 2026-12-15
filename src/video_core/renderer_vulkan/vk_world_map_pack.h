// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once

#include "oot3d/world_map_pack.h"
#include "video_core/custom_textures/custom_tex_manager.h"
#include "video_core/renderer_vulkan/vk_texture_runtime.h"

namespace Vulkan {
// Disk decoding uses the normal texture-pack worker. Stage a source once,
// outside the draw, and retire replaced images after queued GPU work completes.
class WorldMapPack {
    using Sheets=OOT3D::WorldMap::Pack::Sheets;
    using Mask=OOT3D::WorldMap::Pack::Mask;
    VideoCore::CustomTexManager& manager;
    std::shared_ptr<const Sheets> sources;
    std::shared_ptr<const Mask> uploaded_mask;
    std::array<VideoCore::Material*,2> materials{};
    std::array<std::unique_ptr<Surface>,3> images{};
    std::vector<std::pair<u64,std::unique_ptr<Surface>>> retired;
    static std::unique_ptr<Surface> UploadRGBA(TextureRuntime& runtime,u32 width,u32 height,
                                               std::span<const u8> rgba) {
        VideoCore::SurfaceParams p;
        p.width=p.stride=width;p.height=height;p.pixel_format=VideoCore::PixelFormat::RGBA8;
        p.UpdateParams();
        auto image=std::make_unique<Surface>(runtime,p);
        const auto staging=runtime.FindStaging(static_cast<u32>(rgba.size()),true);
        std::copy(rgba.begin(),rgba.end(),staging.mapped.begin());
        image->Upload({staging.offset,staging.size,p.GetRect(),0},staging);
        return image;
    }
    void Retire(TextureRuntime& runtime,std::unique_ptr<Surface>& image) {
        if(image)retired.emplace_back(runtime.GetResourceTick(),std::move(image));
    }
public:
    explicit WorldMapPack(VideoCore::CustomTexManager& manager_) : manager(manager_) {}
    bool Empty() const {return !images[0] && !images[1] && !images[2] && retired.empty();}
    bool Ready(const OOT3D::WorldMap::Pack::Draw& draw) const {
        if(draw.dungeon)return OOT3D::WorldMap::Pack::custom_paper && images[2];
        return draw.mask==uploaded_mask && images[0] && images[1] && images[2];
    }
    vk::ImageView View(unsigned i) const {return images[i]->ImageView();}
    void Tick(TextureRuntime& runtime,bool enabled) {
        namespace Pack=OOT3D::WorldMap::Pack;
        if(!retired.empty()) {
            const auto completed=runtime.GetResourceFreeTick();
            std::erase_if(retired,[&](const auto& entry){return entry.first<=completed;});
        }
        auto next=enabled?Pack::sheets.load():nullptr;
        if(next!=sources) {
            for(auto& image:images)Retire(runtime,image);
            sources=std::move(next);uploaded_mask.reset();materials={};
            if(sources)for(unsigned i=0;i<2;++i) {
                materials[i]=manager.FindAtlas(sources->sheet[i].hashes);
                if(materials[i])manager.PrefetchAtlas(*materials[i]);
            }
            Pack::custom_paper=bool(materials[1]);
            Pack::active=materials[0] || materials[1];
        }
        if(!sources || !Pack::active)return;
        for(const auto* m:materials)if(m && !m->IsDecoded() && !m->IsFailed())return;
        const auto supported=[&](const VideoCore::Material* m) {
            return m && m->IsDecoded() && m->width && m->height && m->Map(VideoCore::MapType::Color)->IsLoaded() &&
                runtime.GetInstance().GetTraits(m->format).transfer_support;
        };
        if(!supported(materials[0]) && !supported(materials[1])) {Pack::active=false;return;}
        Pack::custom_paper=supported(materials[1]);
        for(unsigned i=0;i<2;++i)if(!images[i+1] && (i==0 || Pack::custom_paper)) {
            auto* m=materials[i];
            if(supported(m)) {
                VideoCore::SurfaceParams p;
                p.width=p.stride=512;p.height=256;p.pixel_format=VideoCore::PixelFormat::ETC1A4;
                p.UpdateParams();
                images[i+1]=std::make_unique<Surface>(runtime,VideoCore::SurfaceBase{p,{}},m);
                images[i+1]->UploadCustom(m,0);
            } else images[i+1]=UploadRGBA(runtime,512,256,sources->sheet[i].rgba);
            return; // Spread the two uploads over separate frame boundaries.
        }
        auto mask=Pack::mask.load();
        if(mask && mask!=uploaded_mask) {
            if(!Pack::custom_paper && !mask->native_paper.empty()) {
                Retire(runtime,images[2]);
                images[2]=UploadRGBA(runtime,1024,512,mask->native_paper);
            }
            Retire(runtime,images[0]);
            images[0]=UploadRGBA(runtime,Mask::Width,Mask::Height,mask->rgba);
            uploaded_mask=std::move(mask);
        }
    }
};
}
