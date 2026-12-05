#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

namespace cps2recomp::xmvsf_bison_air_dash {
// Native Bison flight poses from 1,030 CRC-verified XMR states (2026-12-05).
// The animation frame addresses are observed ROM frame records, NOT entry
// pointers to write into a fighter or a replacement for native action dispatch.
constexpr unsigned kBison = 0x1c, kMagneto = 0x0e;
constexpr unsigned kFlightMode = 0x38, kDonorDashMode = 0x3c;
constexpr unsigned kRight = 1, kLeft = 2, kDown = 4, kUp = 8;
struct Pose { uint16_t action; uint32_t observedFrameRecord; };
// Returns no pose for neutral or contradictory directions. The donor command
// recognizer must own neutral defaults, activation and once-per-jump rules.
constexpr Pose pose(unsigned direction, bool facingRight) {
    direction &= 0x0f;
    if (!direction || (direction & 3) == 3 || (direction & 12) == 12)
        return {};
    if (!facingRight)
        direction = (direction & 12) | ((direction & 1) << 1) | ((direction & 2) >> 1);
    switch (direction) {
        case kUp:            return {0x3604, 0x0e72e8};
        case kUp | kLeft:    return {0x3606, 0x0e730c};
        case kLeft:          return {0x3608, 0x0e7248};
        case kDown | kLeft:  return {0x360a, 0x0e7378};
        case kDown:          return {0x360c, 0x0e7354};
        case kDown | kRight: return {0x360e, 0x0e7330};
        case kRight:         return {0x3610, 0x0e7214};
        case kUp | kRight:   return {0x3612, 0x0e72c4};
        default:             return {};
    }
}

struct Motion { int32_t vx, ax, vy, ay; };
constexpr Motion motion(unsigned dir) {
    const int x=(dir&kRight)?1:(dir&kLeft)?-1:0;
    const int y=(dir&kDown)?1:(dir&kUp)?-1:0;
    const bool diagonal=x&&y;
    return {x*(diagonal?0x98000:0xc8000), -x*(diagonal?0x1c00:0x3000),
            y*(diagonal?0x90000:0xc0000), -y*(diagonal?0x1800:0x2c00)};
}
inline unsigned w(const uint8_t* r,unsigned p){return (unsigned(r[p])<<8)|r[p+1];}
inline uint32_t l(const uint8_t* r,unsigned p){return (uint32_t(w(r,p))<<16)|w(r,p+2);}
inline void sw(uint8_t* r,unsigned p,unsigned v){r[p]=uint8_t(v>>8);r[p+1]=uint8_t(v);}
inline void sl(uint8_t* r,unsigned p,uint32_t v){sw(r,p,v>>16);sw(r,p+2,v);}
inline bool span(unsigned n,unsigned p,unsigned bytes){return p<=n&&bytes<=n-p;}
inline unsigned directionCode(unsigned direction,bool facingRight){
    const unsigned relative=facingRight?direction:((direction&12)|((direction&1)<<1)|((direction&2)>>1));
    return (relative&12)|((relative&1)<<1)|((relative&2)>>1);
}
// Exact observed European data layout, checked via the native action table.
// Never substitute Magneto's picture or hurtbox table.
inline bool resolve(const uint8_t* rom,unsigned n,Pose p,unsigned& frame){
    if(!rom||!p.action||!span(n,0x08a918+kBison*2,4))return false;
    const unsigned table=l(rom,0x08a918+kBison*2);
    if(!table||!span(n,table,0x38))return false;
    const unsigned off=w(rom,table+0x36);
    if(!off||!span(n,table+off,(p.action&255)+2))return false;
    const unsigned section=table+off;
    const unsigned entry=w(rom,section+(p.action&255));
    if(!entry||!span(n,section+entry,32))return false;
    frame=section+entry;
    return frame==p.observedFrameRecord;
}
inline bool begin(uint8_t* r,unsigned p,const uint8_t* rom,unsigned n,unsigned input){
    const unsigned mode=r[p+0xa0],dir=input&15;
    if(w(r,p+0x52)!=kBison||w(r,p+6)||r[p+0x85]||w(r,p+8)!=2||
       (mode!=6&&mode!=0x1c)||w(r,p+0x10)>=0x1d8||r[p+0x131])return false;
    const unsigned action=w(r,p+0x60);
    // Ordinary and superjump locomotion only, never flight, attack or hitstun.
    if(!(action==0x0200||action==0x0202||action==0x0204||
         action==0x020c||action==0x020e||action==0x0210||
         action==0x0214||action==0x0216))return false;
    const bool right=(r[p+0x4b]&1)!=0;
    const Pose selected=pose(dir,right);
    unsigned frame=0;
    if(!resolve(rom,n,selected,frame))return false;
    const unsigned boxBase=l(r,p+0x68);
    const unsigned boxIndex=w(rom,frame+0xe);
    if(!span(n,boxBase,16)||boxIndex>(n-boxBase-16)/16)return false;
    const unsigned box=boxBase+boxIndex*16;
    const auto v=motion(dir);
    // Same native action/next-frame layout used by the model viewer's
    // CopyFrameBoxSets; validate all ROM addresses before any guest write.
    sl(r,p+0x34,frame);sl(r,p+0x38,frame+16);
    sw(r,p+0x3c,w(rom,frame));sw(r,p+0x3e,1);
    sl(r,p+0x40,l(rom,frame+4));sl(r,p+0x62,l(rom,frame+8));
    sw(r,p+0x66,w(rom,frame+12));
    for(unsigned i=0;i<16;i+=4)sl(r,p+0x70+i,l(rom,box+i));
    sw(r,p+0x60,selected.action);
    sl(r,p+0x14,uint32_t(v.vx));sl(r,p+0x18,uint32_t(v.ax));
    sl(r,p+0x1c,uint32_t(v.vy));sl(r,p+0x20,uint32_t(v.ay));
    r[p+0x4c]=uint8_t(directionCode(dir,right));
    sw(r,p+0x4e,24); // donor 22 after its first two native movement ticks
    sw(r,p+0xa0,0x3c00|mode);
    sw(r,p+0xa2,right?1:0);
    r[p+0x131]=1; // native airborne dash-used byte, observed 0 -> 1
    return true;
}
struct Controller {
    bool held[2]{};
    bool used[2]{};
    bool live=false;
    unsigned lastId[2]{};
    void before(uint8_t* r,const uint8_t* rom,unsigned n,unsigned p1,unsigned p2,bool enabled){
        if(!enabled||!r){*this=Controller{};return;}
        live=true;
        const unsigned inputs[]={p1,p2};
        for(unsigned side=0;side<2;++side){
            const unsigned p=0x4000+side*0x400,id=w(r,p+0x52);
            const bool chord=(inputs[side]&0x70)==0x70;
            const bool edge=chord&&!held[side];
            held[side]=chord;
            if(id!=lastId[side]||w(r,p+0x10)>=0x1d8)used[side]=false;
            lastId[side]=id;
            if(!edge||used[side]||id!=kBison||!w(r,p)||!r[p+3])continue;
            if(begin(r,p,rom,n,inputs[side])){
                used[side]=true;
                if(std::getenv("XMVSF_BISON_DASH_TRACE"))
                    std::fprintf(stderr,"XMVSF BISON DASH side=%u action=%04X mode=%04X dir=%X timer=%u\n",
                                 side+1,w(r,p+0x60),w(r,p+0xa0),inputs[side]&15,w(r,p+0x4e));
            }
        }
    }
};
static_assert(std::is_trivially_copyable_v<Controller>);

} // namespace cps2recomp::xmvsf_bison_air_dash
