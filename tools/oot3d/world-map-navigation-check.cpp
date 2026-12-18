// SPDX-License-Identifier: GPL-2.0-or-later
#include "oot3d/world_map_navigation.h"
#include <cassert>
#include <fstream>
#include <iostream>
#include <map>

using namespace OOT3D::WorldMapNavigation;
struct Memory {
    std::map<U32,U32> words;
    std::optional<U32> Read(U32 at) {
        const auto i=words.find(at);
        return i==words.end()?std::nullopt:std::optional<U32>{i->second};
    }
};
int main(int argc,char** argv) {
    Memory m;
    Points points{36,47,64,50,81,70,116,165,148,79,164,40,186,80,197,24,213,46,243,87,268,104,291,54};
    if(argc>1) {
        std::ifstream file(argv[1],std::ios::binary);assert(file);
        for(U32 pc=0x2d23d4;pc<=0x2f0a30;pc+=4) {
            if(pc==0x2d23d4)file.seekg(pc-0x100000);
            assert(file.read(reinterpret_cast<char*>(&m.words[pc]),4));
        }
        assert(CodeMatches(m));
        m.words[Lookup.pc+4]^=1;assert(!CodeMatches(m));
        file.seekg(*m.Read(0x2f0a08)-0x100000);
        Points native;assert(file.read(reinterpret_cast<char*>(native.data()),sizeof(native)));
        assert(native==points);
    }
    Points mq=points;
    for(unsigned i=0;i<Count;++i)mq[i*2]=304-points[i*2];
    constexpr U32 all=(1u<<Count)-1;
    assert(Destination(points,all,0,2)==1 && Destination(points,all,1,2)==2);
    assert(Destination(points,all,4,0)==5 && Destination(points,all,4,4)==3);
    assert(Destination(points,all,0,6)==0 && Destination(points,all,11,2)==11);
    for(U32 mask=1;mask<=all;++mask) {
        std::array<U32,Count> reach{};
        for(unsigned i=0;i<Count;++i)if(mask&(1u<<i)) {
            reach[i]=1u<<i;
            for(unsigned d=0;d<8;++d) {
                const auto next=Destination(points,mask,i,d);
                assert(next<Count && (mask&(1u<<next)));
                assert(next==Destination(mq,mask,i,(8-d)%8));
                if(d&1)continue;
                if(next!=i) {
                    const unsigned axis=d==0 || d==4?1:0;
                    assert((points[next*2+axis]-points[i*2+axis])*(d==0 || d==6?-1:1)>0);
                }
                reach[i]|=1u<<next;
            }
        }
        // Every discovered marker must be reachable with four directions alone.
        for(unsigned j=0;j<Count;++j)for(auto& row:reach)if(row&(1u<<j))row|=reach[j];
        for(auto row:reach)assert(!row || row==mask);
    }
    constexpr U32 markers=0x1230000,stack=0x0ffff000;
    m.words[Owner+0x2c]=markers;m.words[Owner+0x48]=0;
    for(unsigned i=0;i<Count;++i)m.words[markers+0x18+4*i]=(i==0 || i==4);
    std::array<U32,16> regs{};
    regs[6]=Owner;regs[7]=stack+0x70;regs[13]=stack;regs[15]=Lookup.pc+4;
    for(bool mirror:{false,true}) {
        for(unsigned i=0;i<points.size();++i)m.words[regs[7]+4*i]=std::bit_cast<U32>((mirror?mq:points)[i]);
        regs[0]=mirror?6:2;
        auto r=regs;Navigate(m,r,true);
        assert(r[15]==Select && r[4]==4 && r[8]==255);
        r=regs;r[0]=8-regs[0];Navigate(m,r,true);
        assert(r[15]==Refresh && m.words[Owner+0x48]==0);
    }
    m.words[Owner+0x48]=4;
    regs[1]=99;
    auto expected=regs;expected[1]=4;
    auto r=regs;Navigate(m,r,false);assert(r==expected);
    m.words.erase(markers+0x18);r=regs;Navigate(m,r,true);assert(r==expected);
    std::cout<<"World map navigation passed for all 4095 discovery masks, mirrored layouts and native fallback\n";
}
