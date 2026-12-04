// Shared native-palette-driven effects for every inserted XMVSF stage.
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>

namespace port::xmvsf_home::stagefx {
struct Effect {
    int scale=255;
    std::array<int,3> add{};
    bool Identity() const {return scale==255 && add[0]==0 && add[1]==0 && add[2]==0;}
    uint32_t Apply(uint32_t pixel) const {
        if(Identity())return pixel;
        uint32_t out=pixel&0xff000000u;
        for(unsigned c=0;c<3;++c){
            const int v=int((pixel>>(8*c))&255u);
            out|=uint32_t(std::clamp((v*scale+127)/255+add[c],0,255))<<(8*c);
        }
        return out;
    }
};
inline Effect White(){return {0,{255,255,255}};}
// The donor's scroll 2/3 palette is the native stage's lighting signal.
// Exclude transparent pens and unused black entries from the reference.
// A broad, coherent change is required; small actor/palette animations
// must not tint the entire replacement stage.
class Flash {
    static constexpr unsigned First=0x400,End=0x800,Count=End-First;
    std::array<uint32_t,Count> reference_{};
    uint32_t backdrop_=0;
    uint64_t frame_=~uint64_t(0);
    unsigned energy_=0;
    bool ready_=false;
    Effect effect_{};
    static unsigned Energy(const uint32_t* p){
        unsigned total=0;
        for(unsigned n=First;n<End;++n)if((n&15u)!=15u){
            const auto v=p[n];
            total+=(v&255u)+((v>>8)&255u)+((v>>16)&255u);
        }
        return total;
    }
    void Capture(const uint32_t* p,unsigned energy){
        std::copy(p+First,p+End,reference_.begin());
        backdrop_=p[0xbff]&0xffffffu;energy_=energy;ready_=true;
    }
    Effect Fit(const uint32_t* p)const{
        unsigned count=0,changed=0,white=0,black=0;
        int sumBase=0,sumNow=0;
        std::array<std::array<unsigned,511>,3> histogram{};
        for(unsigned n=0;n<Count;++n){
            const auto a=reference_[n]&0xffffffu,b=p[First+n]&0xffffffu;
            if((n&15u)==15u || !a)continue;
            ++count;
            white+=b==0xffffffu;black+=b==0;
            int distance=0;
            for(unsigned c=0;c<3;++c){
                const int x=int((a>>(8*c))&255u),y=int((b>>(8*c))&255u);
                sumBase+=x;sumNow+=y;distance+=std::abs(x-y);
                ++histogram[c][y-x+255];
            }
            changed+=distance>=24;
        }
        if(count<32)return {};
        if(white*100>=count*95)return White();
        if(black*100>=count*95)return {0,{0,0,0}};
        if(changed*100<count*45)return {};
        const int limit=int(count)*3*255;
        const int delta=sumNow-sumBase;
        const int amount=delta>=0?
            std::clamp(delta*255/std::max(1,limit-sumBase),0,255):
            std::clamp(-delta*255/std::max(1,sumBase),0,255);
        const int tint=delta>=0?amount:0;
        Effect candidates[2]={{255-amount,{tint,tint,tint}},{}};
        for(unsigned c=0;c<3;++c){
            unsigned cumulative=0;
            for(int i=0;i<511;++i){
                cumulative+=histogram[c][i];
                if(cumulative*2>=count){candidates[1].add[c]=i-255;break;}
            }
        }
        Effect best{};unsigned bestError=~0u;
        for(const auto& candidate:candidates){
            if(candidate.Identity())continue;
            unsigned error=0,agreement=0;
            for(unsigned n=0;n<Count;++n){
                const auto a=reference_[n]&0xffffffu,b=p[First+n]&0xffffffu;
                if((n&15u)==15u||!a)continue;
                const auto predicted=candidate.Apply(a);
                unsigned e=0;
                for(unsigned c=0;c<3;++c)
                    e+=unsigned(std::abs(int((predicted>>(8*c))&255u)-int((b>>(8*c))&255u)));
                error+=e;agreement+=e<=36;
            }
            if(agreement*100>=count*75 && error<=count*24 && error<bestError){
                best=candidate;bestError=error;
            }
        }
        return best;
    }
public:
    void Reset(){*this=Flash{};}
    Effect Observe(const uint32_t* p,uint64_t frame,unsigned phase){
        if(!p)return {};
        // The backdrop itself is a native full-white signal, including
        // when the scroll layers have been switched off.
        if(ready_ && backdrop_!=0xffffffu && (p[0xbff]&0xffffffu)==0xffffffu)return White();
        if(frame_==frame)return effect_;
        frame_=frame;effect_={};
        const unsigned energy=Energy(p);
        unsigned usable=0,nonwhite=0;
        for(unsigned n=First;n<End;++n)if((n&15u)!=15u){
            const auto v=p[n]&0xffffffu;
            usable+=v!=0;nonwhite+=v!=0 && v!=0xffffffu;
        }
        // During round entry the donor fades in. Retain the brightest
        // non-flat reference; once combat begins, never learn a flash.
        if((!ready_ || (phase<8 && energy>energy_)) && usable>=32 && nonwhite>=32){
            Capture(p,energy);
        }
        if(ready_)effect_=Fit(p);
        return effect_;
    }
};
}
