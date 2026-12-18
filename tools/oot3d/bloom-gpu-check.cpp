// SPDX-License-Identifier: GPL-2.0-or-later
#include <iostream>
#include <limits>
#include <stdexcept>
#include <QCoreApplication>
#include <QTemporaryDir>
#include "common/file_util.h"
#include "common/logging/backend.h"
#include "core/frontend/emu_window.h"
#include "video_core/renderer_vulkan/vk_descriptor_update_queue.h"
#include "video_core/renderer_vulkan/vk_instance.h"
#include "video_core/renderer_vulkan/vk_render_manager.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_texture_runtime.h"
#include "video_core/renderer_vulkan/vk_scene_effects.h"

class HeadlessWindow final : public Frontend::EmuWindow {
public:
    HeadlessWindow() {
#ifdef __APPLE__
        window_info.type=Frontend::WindowSystemType::MacOS;
#elif defined(_WIN32)
        window_info.type=Frontend::WindowSystemType::Windows;
#else
        window_info.type=Frontend::WindowSystemType::X11;
#endif
    }
    void PollEvents() override {}
};
static void Require(bool condition, const char* message) {
    if(!condition)throw std::runtime_error(message);
}
static void CheckBloom(const Vulkan::Instance& instance,Vulkan::Scheduler& scheduler, u32 scale, u32 native_width=240) {
    Vulkan::RenderManager manager(instance,scheduler);
    Vulkan::DescriptorUpdateQueue updates(instance);
    Vulkan::TextureRuntime runtime(instance,scheduler,manager,updates,3);
    scheduler.RegisterOnSubmit([&]{manager.EndRendering();});
    scheduler.RegisterOnDispatch([&]{updates.Flush();});
    {
        Vulkan::SceneEffects effects(instance,scheduler,manager,updates);
        const u32 width = native_width * scale, height = 400 * scale;
        const vk::Rect2D region{{0,0},{width,height}};
        VideoCore::SurfaceParams params;
        params.addr=0x18500000;params.width=params.stride=width;params.height=height;
        params.res_scale=1;params.pixel_format=VideoCore::PixelFormat::RGBA8;params.UpdateParams();
        Vulkan::Surface color(runtime,params);
        params.pixel_format=VideoCore::PixelFormat::D24S8;params.UpdateParams();
        Vulkan::Surface depth(runtime,params);
        Vulkan::Framebuffer world(runtime,{},&color,&depth);
        const Vulkan::SceneEffects::DepthInput depth_input{depth.Image(),depth.DepthView(),depth.Aspect()};
        for(bool with_depth:{false,true}) {
            Vulkan::Framebuffer target(runtime,{},&color,with_depth?&depth:nullptr);
            const auto paint=[&](float intensity, int stripe_x = 0, bool fxaa = false, bool diagonal = false, bool ridge = false, int ridge_offset = 0, bool full_scene = false, bool transfer = false) {
                const auto begin=[&]{manager.BeginRendering(&target,color.GetScaledRect());};
                const auto rectangle=[&](vk::Rect2D rect,float luminance) {
                    scheduler.Record([rect,luminance](vk::CommandBuffer cmd) {
                        const vk::ClearAttachment clear{vk::ImageAspectFlagBits::eColor,0,
                            vk::ClearValue{vk::ClearColorValue{std::array<float,4>{luminance,luminance,luminance,0.75f}}}};
                        cmd.clearAttachments(clear,vk::ClearRect{rect,0,1});
                    });
                };
                begin();rectangle(region,0.125f);rectangle({{80,100},{40,40}},1.f);
                if (stripe_x) rectangle({{stripe_x,800},{3,400}},1.f);
                const vk::Rect2D area=diagonal?vk::Rect2D{{8,8},{width-16,height-16}}:region;
                if(ridge) {
                    const auto clear_depth=[&](vk::Rect2D rect, float value) {
                        scheduler.Record([rect,value](vk::CommandBuffer cmd) {
                            const vk::ClearAttachment clear{vk::ImageAspectFlagBits::eDepth,0,
                                vk::ClearValue{.depthStencil={value,0}}};
                            cmd.clearAttachments(clear,vk::ClearRect{rect,0,1});
                        });
                    };
                    manager.BeginRendering(&world,color.GetScaledRect());
                    rectangle(region,.84f);clear_depth(region,1.f);
                    // Include textured sky above a uniform patch used to measure sky glow.
                    for (unsigned y=0; y<height/4; y+=12*scale)
                        rectangle({{0,int(y)},{width,5*scale}},.69f);
                    const unsigned slot=with_depth?1:0;
                    const auto sky=effects.CaptureSky(slot,color.Image(),world.ImageView(VideoCore::SurfaceType::Color),
                                                      region.extent,region,depth_input);
                    Require(bool(sky.view),"sky capture failed");
                    manager.BeginRendering(&world,color.GetScaledRect());
                    const auto cliff_y=height/2+ridge_offset;
                    const vk::Rect2D cliff{{0,int(cliff_y)},{width,height-cliff_y}};
                    rectangle(cliff,.24f);clear_depth(cliff,.55f);
                    // A foreground object exactly matches sky color. Only depth distinguishes it.
                    rectangle({{int(width/2),int(height*3/4)},{12,12}},.84f);
                    if(transfer) {
                        auto stale=sky;stale.depth=vk::Image{};
                        Require(!effects.FinishSky(color,depth,stale,{fxaa,intensity}),"accepted stale depth");
                        Require(!effects.FinishSky(color,depth,sky,{fxaa,0}),"fallback ignored disabled bloom");
                        Require(effects.FinishSky(color,depth,sky,{fxaa,intensity}),"display transfer bloom failed");
                        begin();
                    } else if(intensity>0 || fxaa) {
                        const Vulkan::SceneEffects::Options options{fxaa,intensity};
                        Require(effects.Prepare(color.Image(),target.ImageView(VideoCore::SurfaceType::Color),
                            region.extent,region,options,full_scene ? nullptr : &sky,
                            full_scene ? nullptr : &depth_input),"sky composite preparation failed");
                        begin();effects.Composite(target.RenderPass(),region,options);
                    } else begin();
                    rectangle({{0,int(height/2)},{12,12}},.5f); // Label covering the actual halo.
                } else {
                    const auto apply=[&](Vulkan::SceneEffects::Options options) {
                        Require(effects.Prepare(color.Image(),target.ImageView(VideoCore::SurfaceType::Color),
                            region.extent,area,options),"prepare scene effects");
                        begin();effects.Composite(target.RenderPass(),area,options);
                    };
                    if(intensity>0)apply({false,intensity}); // End of the sky draw sequence.
                    rectangle({{100,115},{30,15}},.25f); // Terrain in front of the glowing sky.
                    rectangle({{int(width)-55,int(height)-55},{25,25}},1.f); // Bright foreground object.
                    if(diagonal)for(int y=0;y<96;++y)rectangle({{y/2,y},{16,1}},1.f);
                    if(fxaa)apply({true,0}); // End of the world draw sequence.
                    rectangle({{74,108},{6,20}},0.5f); // Dim HUD overlaps the glowing edge.
                    rectangle({{40,240},{12,12}},1.f); // White HUD on a dark background.
                }
                manager.EndRendering();
                // A 2400x2000 capture exceeds the 16 MiB download buffer.
                std::vector<u8> pixels(width*height*4);
                for(u32 y=0;y<height;y+=512) {
                    auto rect=color.GetRect();
                    rect.bottom=y;rect.top=std::min(y+512,height);
                    const auto staging=runtime.FindStaging(width*rect.GetHeight()*4,false);
                    color.Download({.buffer_offset=staging.offset,.buffer_size=staging.size,
                        .texture_rect=rect,.texture_level=0},staging);
                    std::copy_n(staging.mapped.begin(),staging.size,pixels.begin()+y*width*4);
                }
                return pixels;
            };
            const auto ridge_off=paint(0,0,false,false,true);
            const auto ridge_max=paint(1,0,false,false,true);
            const auto ridge_on=paint(.55f,0,false,false,true);
            Require(paint(.55f,0,false,false,true,0,false,true)==ridge_on,"transfer changed skyline glow");
            Require(paint(1,0,true,false,true,0,false,true)==paint(1,0,true,false,true),
                    "transfer changed FXAA or full intensity glow");
            const auto pixel=[&](const auto& buffer,unsigned x,unsigned y) {return buffer[(y*width+x)*4];};
            const auto delta=[&](unsigned x,unsigned y) {
                return int(pixel(ridge_on,x,y))-int(pixel(ridge_off,x,y));
            };
            const unsigned sky_y=height/3;
            const int sky_lift=delta(width/2,sky_y);
            Require(sky_lift>0 && pixel(ridge_max,width/2,sky_y)>pixel(ridge_on,width/2,sky_y),
                    "bright sky did not brighten with increasing bloom intensity");
            for(unsigned y=sky_y; y<height*2/5; ++y)
                Require(pixel(ridge_max,width/2,y)==pixel(ridge_max,width/2,sky_y),
                        "bloom introduced stripes across uniform sky");
            const int edge=delta(width/2,height/2+scale);
            Require(edge>=5,"no visible spill on the cliff at default intensity");
            Require(delta(width/2,height/2+12*scale)<edge,"ridge halo did not taper away");
            Require(delta(width/2,height*3/4)==0 && delta(width/2-1,height*3/4)==0,"occluded sky emitted glow");
            Require(delta(5,height/2+3)==0,"HUD overlay received skyline bloom");
            std::cout<<"Ridge at "<<scale<<"x, 55% intensity: cliff edge +"<<edge<<"/255, flat sky +"<<sky_lift<<"/255\n";
            // A dark cliff contributes no highlights in the original full-scene pass.
            // Its halo should match the sky-only pass at the edge and through the falloff.
            if (scale == 4) {
                const auto original=paint(.45f,0,false,false,true,0,true);
                const auto current=paint(.45f,0,false,false,true);
                for (unsigned distance : {0u,1u,2u,4u,8u}) {
                    const auto y=height/2+distance*scale;
                    const int base=pixel(ridge_off,width/2,y);
                    const int old_lift=pixel(original,width/2,y)-base;
                    const int new_lift=pixel(current,width/2,y)-base;
                    std::cout<<"Ridge at +"<<distance<<", 45%: full scene "<<old_lift
                             <<", visible sky "<<new_lift<<'\n';
                    Require(std::abs(old_lift-new_lift)<=2,"skyline halo diverged from full-scene bloom");
                }
                continue;
            }
            const auto plain=paint(0),low=paint(.45f),high=paint(1);
            unsigned glow_pixels=0,brighter=0;
            for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
                const auto i=(y*width+x)*4;
                const bool hud=(x>=74 && x<80 && y>=108 && y<128) || (y>=220 && y<270);
                for(unsigned c=0;c<4;++c) {
                    const bool terrain=x>=100 && x<130 && y>=115 && y<130;
                    const bool object=x>=width-62 && x<width-23 && y>=height-62 && y<height-23;
                    if(hud || terrain || object)Require(plain[i+c]==high[i+c],"foreground or HUD received bloom");
                    if(high[i+c]>plain[i+c])++glow_pixels;
                    if(high[i+c]>low[i+c])++brighter;
                }
            }
            Require(glow_pixels>100 && brighter>100,"bright sky edge did not bloom with increasing strength");
            for(float strength:{0.f,.45f}) {
                const auto baseline=paint(strength,0,false,true);
                const auto smoothed=paint(strength,0,true,true);
                unsigned softened=0;
                for(unsigned y=0;y<height;++y)for(unsigned x=0;x<width;++x) {
                    const auto i=(y*width+x)*4;
                    const bool outside=x<8 || y<8 || x>=width-8 || y>=height-8;
                    const bool hud=x>=74 && x<80 && y>=108 && y<128;
                    const bool flat=x>=10 && x<30 && y>=280 && y<300;
                    if(outside || hud || flat)
                        Require(std::equal(baseline.begin()+i,baseline.begin()+i+4,smoothed.begin()+i),
                                "FXAA changed pixels outside the scene, flat color, or HUD");
                    Require(baseline[i+3]==smoothed[i+3],"FXAA changed destination alpha");
                    if(y>=20 && y<80 && x>=y/2-1 && x<=y/2+1 &&
                       smoothed[i]!=baseline[i] && smoothed[i]>32 && smoothed[i]<255)++softened;
                }
                Require(softened>30,"FXAA failed to smooth the diagonal edge");
            }
            if(scale==5) {
                // Pan a high-contrast skyline one render pixel at a time. Sample
                // the same point on the cliff as it crosses a whole glow texel.
                int faint=255,bright=0;
                for(int shift=0;shift<=16;++shift) {
                    const auto moved=paint(1,0,false,false,true,shift);
                    const int value=pixel(moved,width/2,height/2+shift+scale);
                    faint=std::min(faint,value);bright=std::max(bright,value);
                }
                std::cout<<"Panning skyline edge luminance: "<<faint<<" to "<<bright<<std::endl;
                Require(bright-faint<=4,"skyline halo pulses during a one-pixel pan");
            }
            if (scale == 5 && !with_depth) {
                unsigned min_energy = std::numeric_limits<unsigned>::max(), max_energy = 0;
                for (int x = 500; x < 517; ++x) {
                    const auto pixels = paint(1, x);
                    unsigned energy = 0;
                    for (int dx = -70; dx <= 70; ++dx) {
                        if (dx >= 0 && dx < 3) continue; // Measure only the halo.
                        const auto index = (1000 * width + x + dx) * 4;
                        for (int c = 0; c < 4; ++c)
                            energy += std::max(0, int(pixels[index+c]) - int(plain[index+c]));
                    }
                    min_energy = std::min(min_energy, energy);
                    max_energy = std::max(max_energy, energy);
                }
                std::cout << "Moving highlight halo energy at 5x: " << min_energy << " to " << max_energy << '\n';
                Require(max_energy && min_energy >= max_energy * .90,
                        "moving highlight flickered across the bloom sample grid");
            }
        }
        scheduler.Finish();scheduler.WaitWorker();
    }
    scheduler.RegisterOnSubmit([]{});scheduler.RegisterOnDispatch([]{});
    std::cout<<"FXAA diagonal, flat color, alpha, HUD and subrectangle checks passed. Bloom GPU check passed: sky highlights glow, intensity changes the halo, and foreground and HUD match bloom-off on both render passes\n";
}
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);QTemporaryDir directory;
    FileUtil::SetUserPath(directory.path().toStdString());
    Common::Log::Initialize();Common::Log::Start();
    try {
        HeadlessWindow window;Vulkan::Instance instance(window,0);Vulkan::Scheduler scheduler(instance);
        scheduler.RegisterOnSubmit([]{});scheduler.RegisterOnDispatch([]{});
        CheckBloom(instance,scheduler,1);
        CheckBloom(instance,scheduler,4);
        CheckBloom(instance,scheduler,5);
        CheckBloom(instance,scheduler,5,480); // 2400x2000 target from the right-stick capture.
        return 0;
    } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
