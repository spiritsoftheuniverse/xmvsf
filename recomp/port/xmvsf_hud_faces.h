// Health HUD faces: direct 4-bit ROM pen indices, never RGB projection.
#pragma once
#include <array>
#include <cstdint>
#include <vector>
#include "xmvsf_selection_palette.h"
namespace port::xmvsf_hud_faces {
constexpr int Width=48,Height=32;
// Bison group 8 has the original body pen ordering; group 16 is
// the duplicate with altered/flattened indices. No portrait-only tint.
inline constexpr int Groups[19]={0,1,2,5,6,7,4,3,-1,9,10,18,14,15,8,17,12,13,11};
inline constexpr unsigned Tile(unsigned group,unsigned col){
    const unsigned i=group*3+col;
    return 0x15bb0u+(i/16)*32+i%16;
}
// Indexed HUD faces have their own pen semantics. Keep the mapping
// independent of the large RGB portrait projection. Default identity
// preserves the established ROM index layout; individual rows can be
// calibrated from native HUD captures without affecting other fighters.
inline constexpr auto PortraitPenMap=[] {
    std::array<std::array<unsigned,16>,19> map{};
    for(auto& row:map)for(unsigned pen=0;pen<16;++pen)row[pen]=pen;
    return map;
}();
struct Face {
    bool valid=false;
    std::array<uint8_t,Width*Height> indices{};
    std::array<std::array<uint16_t,16>,2> original{};
};
class Atlas {
    std::array<Face,19> faces_{};
public:
    void Load(const std::vector<uint8_t>& gfx,const std::vector<uint8_t>& program){
        const auto word=[&](size_t at){return unsigned(program[at])*256u+program[at+1];};
        for(unsigned who=0;who<19;++who){
            auto& face=faces_[who];face=Face{};
            const int group=Groups[who];
            if(group<0||program.size()<0x1145a8u+19*4u)continue;
            const size_t at=0x1145a8u+who*4u;
            const size_t base=(word(at)<<16)|word(at+2);
            if(base<0x100000u||base+0x80u>program.size())continue;
            if(size_t(Tile(unsigned(group),2)+16u+1u)*128u>gfx.size())continue;
            for(unsigned bank=0;bank<2;++bank)for(unsigned pen=0;pen<16;++pen)
                face.original[bank][pen]=uint16_t(word(base+bank*0x60u+pen*2u)&0xfffu);
            for(unsigned col=0;col<3;++col)for(unsigned y=0;y<32;++y){
                const unsigned tile=Tile(unsigned(group),col)+(y/16)*16;
                const size_t src=size_t(tile)*128+(y%16)*8;
                for(unsigned x=0;x<16;++x){
                    const size_t plane=src+(x/8)*4;
                    unsigned pen=0;
                    for(unsigned bit=0;bit<4;++bit)
                        pen|=((gfx[plane+bit]>>(7-x%8))&1u)<<bit;
                    face.indices[y*Width+col*16+x]=uint8_t(pen);
                }
            }
            face.valid=true;
        }
    }
    const Face* Get(unsigned id)const{
        if((id&1u)||id>36u||!faces_[id/2].valid)return nullptr;
        return &faces_[id/2];
    }
    uint32_t Pixel(const Face& face,unsigned id,unsigned nativeBank,int matchSlot,unsigned pen)const{
        if(pen==15u)return 0;
        const auto& catalog=xmvsf_select_palette::Current();
        const auto* chosen=matchSlot>=0?catalog.Get(id,unsigned(matchSlot)):nullptr;
        const unsigned mapped=PortraitPenMap[id/2][pen];
        const unsigned rgb=chosen?chosen->pens[mapped]:face.original[nativeBank&1u][mapped];
        return 0xff000000u|((rgb&15u)*17u<<16)|(((rgb>>4)&15u)*17u<<8)|(((rgb>>8)&15u)*17u);
    }
};
static_assert(Tile(5,0)==0x15bbfu&&Tile(5,1)==0x15bd0u);
static_assert(Groups[11]==18&&Groups[18]==11&&Groups[8]==-1&&Groups[14]==8);
}
