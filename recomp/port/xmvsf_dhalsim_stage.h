// Maharaja's Palace: two authored CPS1 planes and four native elephant actors.
#pragma once
#include "xmvsf_stage_raster.h"
#include <cstdio>
#include <stdexcept>
#include <string>
#include <utility>

namespace port::xmvsf_home::dhalsim_stage {
constexpr int W=384,H=224,ArtW=1024,ArtH=512;
constexpr int Down=12;
inline constexpr int X(int camera){return -256-std::clamp(camera,0,384);}
inline constexpr int Y(int camera){return H-ArtH+256-std::clamp(camera,-14,256)+Down;}
static_assert(X(0)==-256&&X(384)==-640&&Y(256)+ArtH==H+Down&&Y(-14)==-6);
inline constexpr std::array<unsigned,5> FightTicks{{45,12,40,12,45}};
inline constexpr std::array<unsigned,4> WinTicks{{45,12,40,12}};
template<size_t N> inline unsigned Pose(const std::array<unsigned,N>& ticks,unsigned t){
    unsigned cycle=0;for(auto n:ticks)cycle+=n;
    t%=cycle;
    for(unsigned i=0;i<N;++i){if(t<ticks[i])return i;t-=ticks[i];}
    return 0;
}
// Independent deterministic clocks: one native action per jittered slot.
// Distinct slot lengths prevent the four elephants settling into lockstep.
// The hash is local to scenery, not guest RNG, and replay/seek safe.
inline constexpr uint32_t Mix(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
    return x;
}
inline unsigned ElephantPose(unsigned id,unsigned t,bool victory){
    constexpr std::array<unsigned,4> FightSlots{{373,449,521,607}};
    constexpr std::array<unsigned,4> WinSlots{{181,211,251,283}};
    const unsigned period=victory?WinSlots[id]:FightSlots[id];
    const unsigned duration=victory?109u:154u;
    const unsigned slot=t/period,local=t%period;
    const unsigned room=period-duration;
    // Leave at least a short idle gap at either end of each slot.
    const unsigned start=12u+Mix((slot+1u)*0x9e3779b9u^(id+1u)*0x85ebca6bu^
        (victory?0xc2b2ae35u:0u))%(room-23u);
    if(local<start||local-start>=duration)return 0;
    const unsigned age=local-start;
    return victory?Pose(WinTicks,age):Pose(FightTicks,age);
}
inline bool Same(uint32_t a,uint32_t b){return a==b||(!(a>>24)&&!(b>>24));}
template<class Image> class State {
    const std::string root_="../cps1_extractor/exports/sf2hf/stages/07_Dhalsim/";
    struct Frame{Image image;int x=0,y=0;};
    struct Actor{
        std::array<Frame,5> fight;
        std::array<Frame,4> win;
        std::vector<uint8_t> mask;
    };
    std::array<Image,2> art_{},scratch_{};
    std::array<Actor,4> actors_{};
    // Native rear frames are fixed mixed regions; front frames are
    // isolated alpha sprites whose native origins move as trunks extend.
    template<class Loader,size_t N> void Read(Loader& load,std::array<Frame,N>& clip,unsigned id,const char* state){
        constexpr int rightX[]={816,760,752,760,816};
        constexpr int frontW[]={206,262,270,262,206};
        for(unsigned n=0;n<N;++n){
            char file[96];std::snprintf(file,sizeof(file),"actors/%03u/%s_%03u.png",id,state,n);
            auto& f=clip[n];f.image=load(root_+file);
            f.x=id==3?368:id==4?720:id==5?258:rightX[n];
            f.y=id<=4?320:n==2?323:325;
            const int w=id<=4?192:frontW[n],h=id<=4?128:n==2?134:132;
            if(!f.image.Valid()||f.image.width!=w||f.image.height!=h||
               f.x<0||f.y<0||f.x+w>ArtW||f.y+h>ArtH)
                throw std::runtime_error("Dhalsim native elephant frame invalid: "+std::string(file));
        }
    }
    void RegisterRear(Actor& a,unsigned id){
        const auto& f=a.fight[0];const auto& ref=f.image;const auto& base=art_[1];
        a.mask.assign(ref.pixels.size(),0);
        unsigned owned=0;
        for(int y=0;y<ref.height;++y)for(int x=0;x<ref.width;++x){
            const size_t i=size_t(y)*ref.width+x,d=size_t(f.y+y)*ArtW+f.x+x;
            const auto before=ref.pixels[i];
            bool changes=false;
            for(const auto& p:a.fight)changes|=!Same(before,p.image.pixels[i]);
            for(const auto& p:a.win)changes|=!Same(before,p.image.pixels[i]);
            // Respect the authored temple, windows and cutouts. Only
            // native changing pixels still present in the authored rest
            // pose belong to this mixed-region animation.
            if(changes&&Same(base.pixels[d],before)){a.mask[i]=1;++owned;}
        }
        std::fprintf(stderr,"Maharaja rear elephant %u: %u registered changing pixels\n",id,owned);
    }
    static void Rear(Image& dst,const Actor& a,const Frame& f){
        const auto& src=f.image;
        for(int y=0;y<src.height;++y)for(int x=0;x<src.width;++x){
            const size_t i=size_t(y)*src.width+x;
            if(a.mask[i])dst.pixels[size_t(f.y+y)*ArtW+f.x+x]=src.pixels[i];
        }
    }
    static void Front(Image& dst,const Actor& a,const Frame& f){
        const auto& rest=a.fight[0];
        // Clear the old silhouette only, including its shadow; do not
        // erase a rectangle of neighboring authored art.
        for(int y=0;y<rest.image.height;++y)for(int x=0;x<rest.image.width;++x){
            if(rest.image.pixels[size_t(y)*rest.image.width+x]>>24)
                dst.pixels[size_t(rest.y+y)*ArtW+rest.x+x]=0;
        }
        for(int y=0;y<f.image.height;++y)for(int x=0;x<f.image.width;++x){
            const auto c=f.image.pixels[size_t(y)*f.image.width+x];
            if(c>>24)dst.pixels[size_t(f.y+y)*ArtW+f.x+x]=c;
        }
    }
public:
    void Clear(){art_={};scratch_={};actors_={};}
    template<class Loader> void Load(Loader load){
        Clear();
        for(unsigned n=0;n<2;++n){
            const auto path=root_+"ds_scroll"+std::to_string(n+1)+".png";
            auto& a=art_[n];a=load(path);
            if(!a.Valid()||a.width!=ArtW||a.height!=ArtH)
                throw std::runtime_error("Dhalsim expects authored 1024x512 PNG: "+path);
        }
        for(unsigned n=0;n<actors_.size();++n){
            auto& a=actors_[n];Read(load,a.fight,n+3,"fight");Read(load,a.win,n+3,"round_over");
            if(n<2)RegisterRear(a,n+3);
        }
        std::fprintf(stderr,"Maharaja's Palace: 2 authored planes, 4 native elephant actors, +12px Y\n");
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned elapsed,bool victory,unsigned victoryElapsed){
        // Both planes track the native ground camera at 100%. No artificial
        // differential parallax; the original overlap supplies depth.
        scratch_=art_;
        for(unsigned n=0;n<actors_.size();++n){
            const unsigned pose=ElephantPose(n,victory?victoryElapsed:elapsed,victory);
            const auto& a=actors_[n];const auto& f=victory?a.win[pose]:a.fight[pose];
            if(n<2)Rear(scratch_[1],a,f);
            else if(pose!=0&&(victory||pose!=4))Front(scratch_[0],a,f);
        }
        for(int layer=1;layer>=0;--layer){
            const auto& a=scratch_[size_t(layer)];
            StageBlit(dst,W,H,a,{0,0,ArtW,ArtH},{X(x),Y(y),ArtW,ArtH});
        }
    }
};
}
