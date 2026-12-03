// Honda animation registration and native-frame clocks.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
namespace port::xmvsf_home::honda_fx {
constexpr int WaterX=309,WaterY=359,FaceX=533,FaceY=279;
struct Offset {int x,y;};
constexpr std::array<Offset,4> Copies{{{0,0},{0,-256},{144,-128},{-464,-128}}};
inline unsigned WaterFrame(unsigned t){constexpr unsigned seq[]={0,1,2,3,2,1};return seq[(t/8)%6];}
inline unsigned FaceFrame(unsigned t,bool win){
    constexpr unsigned seq[]={0,1,2,1};return seq[(t/(win?2u:14u))%4];
}
inline uint32_t SunColor(uint32_t c,unsigned t,bool win){
    // Six rainbow colors with steady chroma; quick hard palette steps on win.
    const unsigned phase=win?(t/3)%6:(t/30)%6;
    constexpr unsigned hues[6][3]={{255,45,45},{255,170,30},{80,240,55},{30,210,255},{80,75,255},{235,45,235}};
    const unsigned r=c&255,g=(c>>8)&255,b=(c>>16)&255;
    const unsigned v=std::min(255u,std::max({r,g,b})+(win?75u:35u));
    const unsigned floor=v/4;
    const auto ch=[&](unsigned n){return floor+(v-floor)*hues[phase][n]/255;};
    return (c&0xff000000u)|ch(0)|(ch(1)<<8)|(ch(2)<<16);
}
inline bool SunInk(uint32_t c){
    const unsigned r=c&255,g=(c>>8)&255,b=(c>>16)&255;
    return (c>>24)==255&&r==g&&r>=51&&r<=119&&
        (b==r+17||(r==119&&b==119));
}
struct Clock {
    bool armed[2]{false,false};
    bool victory=false;
    uint64_t start=0;
    void Reset(){*this=Clock{};}
    void Observe(const uint8_t* r,size_t n,bool active,bool training,uint64_t frame){
        if(!active||!r||n<=0x5005){Reset();return;}
        const unsigned phase=r[0x5000];
        if(!training&&phase<8){Reset();return;}
        const auto hp=[&](size_t p){return unsigned(r[p+0x210])*256u+r[p+0x211];};
        bool trigger=false;
        if(training){
            // The native training reset happens on either active fighter's KO.
            // Arm only after seeing live HP; a reserve/tag or uninitialized
            // zero record cannot start an effect. Both dummy picks are eligible.
            for(unsigned i=0;i<2;++i){
                const size_t p=0x4000u+i*0x400u;
                const unsigned h=hp(p);
                if(phase==8&&r[p]&&h>0&&h<=144)armed[i]=true;
                if((phase==8||phase==10)&&armed[i]&&h==0){trigger=true;armed[i]=false;}
            }
        }else if(phase>=10&&(r[0x5005]==1||r[0x5005]==2)&&!victory)trigger=true;
        if(trigger){victory=true;start=frame;}
        if(victory&&frame<start)start=frame;
        if(training&&victory&&frame-start>=90)victory=false;
    }
    unsigned Elapsed(uint64_t frame,unsigned normal)const{
        return victory?unsigned(frame>=start?frame-start:0):normal;
    }
};
}
