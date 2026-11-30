// Stage18 FBNeo position shortcut, translated to big-endian guest RAM.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
namespace cps2recomp::xmvsf_training {
inline unsigned b(const uint8_t* r,unsigned a){return r[a&0xffffu];}
inline unsigned w(const uint8_t* r,unsigned a){return (b(r,a)<<8)|b(r,a+1);}
inline uint32_t d(const uint8_t* r,unsigned a){return (uint32_t(w(r,a))<<16)|w(r,a+2);}
inline void sd(uint8_t* r,unsigned a,uint32_t v){
    for(unsigned i=0;i<4;++i)r[(a+i)&0xffffu]=uint8_t(v>>(24-8*i));
}
inline bool Live(const uint8_t* r){
    return r&&b(r,0x5000)==8u&&d(r,0xa014)==0x00ff4000u&&
           b(r,0x4000)!=0u&&b(r,0x4400)!=0u;
}
struct Position {
    bool held[2]{};
    unsigned request[2]{};
    void Before(uint8_t* r,uint16_t* players,bool enabled,
                uint16_t start,uint16_t left,uint16_t right){
        request[0]=request[1]=0;
        if(!enabled||!Live(r)){held[0]=held[1]=false;return;}
        for(unsigned i=0;i<2;++i){
            const bool s=players[i]&start,l=players[i]&left,q=players[i]&right;
            if(!s)held[i]=false;
            if(s&&l!=q){
                if(!held[i]){request[i]=l?1u:2u;held[i]=true;}
                players[i]&=uint16_t(~start);
            }
        }
    }
    void After(uint8_t* r,bool enabled){
        const unsigned player=request[0]?0u:1u,desired=request[player];
        request[0]=request[1]=0;
        if(!desired||!enabled||!Live(r))return;
        constexpr unsigned p=0x4000u,q=0x4400u;
        const auto x=d(r,p+0x0c),y=d(r,q+0x0c);
        const int separation=int(w(r,p+0x0c))-int(w(r,q+0x0c));
        if(!separation||separation< -2048||separation>2048)return;
        const bool p1Left=player==0?desired==1:desired==2;
        const bool changed=p1Left!=(x<y);
        if(changed){
            sd(r,p+0x0c,y);sd(r,q+0x0c,x);
            r[p+0x4b]=uint8_t((r[p+0x4b]&~1u)|(p1Left?0u:1u));
            r[q+0x4b]=uint8_t((r[q+0x4b]&~1u)|(p1Left?1u:0u));
        }
        if(std::getenv("XMVSF_TRAINING_TRACE"))
            std::fprintf(stderr,"XMVSF TRAINING POSITION P%u desired=%s changed=%u x1=%08X x2=%08X\n",
                player+1,desired==1?"LEFT":"RIGHT",unsigned(changed),x,y);
    }
};
static_assert(std::is_trivially_copyable_v<Position>);
}
