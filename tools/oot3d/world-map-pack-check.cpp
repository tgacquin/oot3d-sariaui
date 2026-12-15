// SPDX-License-Identifier: GPL-2.0-or-later
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <thread>
#include <QCoreApplication>
#include <QTemporaryDir>
#include "common/file_util.h"
#include "common/logging/backend.h"
#include "core/core.h"
#include "core/frontend/emu_window.h"
#include "core/frontend/image_interface.h"
#include "video_core/renderer_vulkan/vk_descriptor_update_queue.h"
#include "video_core/rasterizer_cache/surface_params.h"
#include "video_core/renderer_vulkan/vk_render_manager.h"
#include "video_core/renderer_vulkan/vk_scheduler.h"
#include "video_core/renderer_vulkan/vk_shader_util.h"
#include "video_core/renderer_vulkan/vk_world_map_pack.h"
#include "video_core/shader/generator/glsl_fs_shader_gen.h"

namespace Pack=OOT3D::WorldMap::Pack;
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
static void Require(bool test,const char* reason) {
    if(!test)throw std::runtime_error(reason);
}

static void Check(const Vulkan::Instance& instance,Vulkan::TextureRuntime& runtime,Vulkan::Scheduler& scheduler,
                  Vulkan::WorldMapPack& pack,bool custom_map,bool custom_paper) {
    using namespace Pica::Shader;
    Pica::RegsInternal regs{};
    regs.texturing.main_config.texture0_enable.Assign(1);
    FSConfig config{regs};UserConfig user{};user.world_map_pack.Assign(true);
    const auto fragment=Generator::GLSL::GenerateFragmentShader(config,user,{.has_separable_shaders=true,.is_vulkan=true});
    Require(!Vulkan::CompileGLSL(fragment,vk::ShaderStageFlagBits::eFragment).empty(),"map fragment compilation");
    auto start=fragment.find("vec4 sampleTexUnit0() {");
    auto end=fragment.find("vec4 sampleTexUnit1()",start);
    Require(start!=std::string::npos && end!=std::string::npos,"map sampler present");
    // Exercise the actual generated sampler over its uploaded images. The two
    // interior probes fit inside one original texel and have different HD ink.
    std::string compute=R"(#version 450
layout(local_size_x=8) in;
layout(binding=0) uniform sampler2D tex0;
layout(binding=1) uniform sampler2D tex1;
layout(binding=2) uniform sampler2D tex2;
layout(binding=3,r32ui) uniform writeonly uimage2D outputImage;
vec2 texcoord0;
vec4 map_pack[14];
)"+fragment.substr(start,end-start)+R"(
void main() {
    uint i=gl_LocalInvocationID.x;
    map_pack[0]=vec4(-48,0,320,240);map_pack[1]=vec4(0,0,320,240);
    map_pack[2]=map_pack[1];map_pack[3]=vec4(1,1,1,0);map_pack[4]=vec4(1,1,1,18);
    map_pack[5]=vec4(0);map_pack[6]=vec4(0);
    map_pack[7]=map_pack[0];map_pack[13]=map_pack[0];
    for(int j=8;j<13;++j)map_pack[j]=vec4(0);
    float x=i<2u?64.125+float(i)*0.25:-16.0;
    texcoord0=vec2((x+48.0)/368.0,0.25);
)";
    if(!custom_paper)compute+="    map_pack[6].w=1.;\n";
    compute+="    imageStore(outputImage,ivec2(i,0),uvec4(packUnorm4x8(sampleTexUnit0())));\n}\n";
    auto device=instance.GetDevice();
    auto module=Vulkan::Compile(compute,vk::ShaderStageFlagBits::eCompute,device);
    auto stage=vk::ShaderStageFlagBits::eCompute;
    using DT=vk::DescriptorType;
    std::array<vk::DescriptorSetLayoutBinding,4> bindings{};
    for(unsigned i=0;i<4;++i)bindings[i]={i,i<3?DT::eCombinedImageSampler:DT::eStorageImage,1,stage};
    auto layout=device.createDescriptorSetLayout({.bindingCount=4,.pBindings=bindings.data()});
    auto pipeline_layout=device.createPipelineLayout({.setLayoutCount=1,.pSetLayouts=&layout});
    auto pipeline=device.createComputePipeline({},{.stage={.stage=stage,.module=module,.pName="main"},.layout=pipeline_layout}).value;
    std::array<vk::DescriptorPoolSize,2> sizes{{{DT::eCombinedImageSampler,3},{DT::eStorageImage,1}}};
    auto pool=device.createDescriptorPool({.maxSets=1,.poolSizeCount=2,.pPoolSizes=sizes.data()});
    auto set=device.allocateDescriptorSets({.descriptorPool=pool,.descriptorSetCount=1,.pSetLayouts=&layout}).front();
    auto sampler=device.createSampler({.magFilter=vk::Filter::eLinear,.minFilter=vk::Filter::eLinear});
    VideoCore::SurfaceParams params;params.width=params.stride=8;params.height=1;
    params.pixel_format=VideoCore::PixelFormat::RGBA8;params.UpdateParams();
    Vulkan::Surface output(runtime,params);
    for(unsigned i=0;i<4;++i) {
        vk::DescriptorImageInfo info{sampler,i<3?pack.View(i):output.StorageView(),vk::ImageLayout::eGeneral};
        device.updateDescriptorSets(vk::WriteDescriptorSet{.dstSet=set,.dstBinding=i,.descriptorCount=1,
            .descriptorType=bindings[i].descriptorType,.pImageInfo=&info},{});
    }
    scheduler.Record([=](vk::CommandBuffer cmd){
        cmd.bindPipeline(vk::PipelineBindPoint::eCompute,pipeline);
        cmd.bindDescriptorSets(vk::PipelineBindPoint::eCompute,pipeline_layout,0,set,{});
        cmd.dispatch(1,1,1);
        cmd.pipelineBarrier(vk::PipelineStageFlagBits::eComputeShader,vk::PipelineStageFlagBits::eTransfer,{},
            vk::MemoryBarrier{.srcAccessMask=vk::AccessFlagBits::eShaderWrite,.dstAccessMask=vk::AccessFlagBits::eTransferRead},{},{});
    });
    const auto read=runtime.FindStaging(32,false);
    output.Download({.buffer_offset=read.offset,.buffer_size=read.size,.texture_rect=output.GetRect()},read);
    scheduler.Finish();scheduler.WaitWorker();
    if(custom_map)Require(read.mapped[0]>245 && read.mapped[4]<10,"sub-texel HD map stripes");
    else Require(read.mapped[2]>245 && read.mapped[0]<10,"original map fallback");
    if(custom_paper)Require(read.mapped[9]>245 && read.mapped[8]<10,"custom parchment crop/orientation");
    else Require(read.mapped[8]>245 && read.mapped[9]>245,"original parchment fallback");
    device.destroySampler(sampler);device.destroyDescriptorPool(pool);device.destroyPipeline(pipeline);
    device.destroyPipelineLayout(pipeline_layout);device.destroyDescriptorSetLayout(layout);device.destroyShaderModule(module);
}
int main(int argc,char** argv) {
    QCoreApplication app(argc,argv);QTemporaryDir temp;
    FileUtil::SetUserPath(temp.path().toStdString()+"/");Common::Log::Initialize();Common::Log::Start();
    try {
        auto& system=Core::System::GetInstance();auto codec=std::make_shared<Frontend::ImageInterface>();
        system.RegisterImageInterface(codec);
        HeadlessWindow window;Vulkan::Instance instance(window,0);Vulkan::Scheduler scheduler(instance);
        Vulkan::RenderManager render(instance,scheduler);Vulkan::DescriptorUpdateQueue updates(instance);
        Vulkan::TextureRuntime runtime(instance,scheduler,render,updates,3);
        scheduler.RegisterOnSubmit([&]{render.EndRendering();});scheduler.RegisterOnDispatch([&]{updates.Flush();});
        for(unsigned bits:{1u,2u,3u}) {
            VideoCore::CustomTexManager manager(system);
            const auto dir=std::filesystem::path(FileUtil::GetUserPath(FileUtil::UserPath::LoadDir))/
                "textures"/fmt::format("{:016X}",bits);
            std::filesystem::create_directories(dir);
            auto sheets=std::make_shared<Pack::Sheets>();
            const bool modern=bits==3;
            for(unsigned i=0;i<2;++i) {
                sheets->sheet[i].hashes={0xa0+i,0xb0+i};
                auto& native=sheets->sheet[i].rgba;native.resize(512*256*4);
                for(unsigned k=0;k<native.size();k+=4)native[k+2]=native[k+3]=255;
                if(!(bits&(1<<i)))continue;
                const unsigned w=2048,h=1024;
                std::vector<u8> pixels(w*h*4);
                for(unsigned y=0;y<h;++y)for(unsigned x=0;x<w;++x) {
                    const unsigned k=(y*w+x)*4;
                    const unsigned top=modern?h-1-y:y;
                    if(i==0)pixels[k]=(x%2==0 && top<h/2)?255:0;
                    if(i==1)pixels[k+1]=(x>=w/2 && top<h/2)?255:0;
                    pixels[k+3]=255;
                }
                auto name=modern?(i?"paper.png":"map.png"):fmt::format("tex1_512x256_{:016X}_13.png",0xa0+i);
                Require(codec->EncodePNG((dir/name).string(),w,h,pixels),"create test pack");
            }
            if(modern)std::ofstream(dir/"pack.json")<<R"({"options":{"skip_mipmap":true,"flip_png_files":false,"use_new_hash":true},"textures":{"B0":"map.png","B1":"paper.png"}})";
            manager.FindCustomTextures(bits);Pack::sheets.store(sheets);
            auto mask=std::make_shared<Pack::Mask>();mask->rgba.assign(mask->Width*mask->Height*4,255);
            if(!(bits&2))mask->native_paper.assign(1024*512*4,255);
            Pack::mask.store(mask);Pack::Draw draw;draw.mask=mask;
            Vulkan::WorldMapPack pack(manager);
            const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
            while(!pack.Ready(draw) && std::chrono::steady_clock::now()<deadline) {
                pack.Tick(runtime,true);std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
            Require(pack.Ready(draw),"pack textures ready before first menu draw");
            Check(instance,runtime,scheduler,pack,bits&1,bits&2);
            pack.Tick(runtime,false);Require(!pack.Ready(draw),"disabled texture pack");
            scheduler.Finish();
        }
        scheduler.RegisterOnSubmit([]{});scheduler.RegisterOnDispatch([]{});
        std::cout<<"GPU map readback passed for map-only, parchment-only, both, HD detail, legacy hashes and pack.json orientation.\n";
    } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
