// Big Factory: authored CPS1 Zangief layers, native CPS2 donor camera.
#pragma once
#include "xmvsf_stage_raster.h"
#include <array>
#include <cstdio>
#include <map>
#include <utility>
#include <stdexcept>
#include <string>
#include <vector>

namespace port::xmvsf_home::zangief_stage {
constexpr int W=384,H=224;
constexpr int ArtW=1024,ArtH=512;
// The authored canvas is right-registered to the 768px playable world,
// like the preceding SF2 stages. Floor and foreground are full-speed;
// the rear factory moves at 45% horizontally. All share native Y.
inline constexpr int X(int width,int camera,int rate){
    return W-width+(384-std::clamp(camera,0,384))*rate/100;
}
inline constexpr int Y(int height,int camera){
    return H-height+256-std::clamp(camera,-14,256);
}
static_assert(X(ArtW,0,100)==-256 && X(ArtW,384,100)==-640);
static_assert(X(ArtW,0,45)==-468 && X(ArtW,384,45)==-640);
static_assert(Y(ArtH,256)+ArtH==H && Y(ArtH,-14)==-18);
template<class Image> class State {
    std::array<Image,3> art_{};
    std::vector<uint32_t> foreground_;
    std::array<Image,3> native_{},crowdGround_{};
    struct Placement {int x,y,first,last;unsigned matches;};
    std::vector<Placement> crowd_;
    // The native patch contains two separate rows of spectators. The
    // authored ground repeats them independently, with different offsets.
    // Register by exact, saturated native pixels, not by native atlas XY.
    struct Sample {int x,y;uint32_t pixel;};
    void Register(int first,int last){
        const auto& f=native_[0];const auto& a=art_[1];
        std::vector<Sample> samples;
        unsigned step=0;
        for(int y=first;y<last;y+=2)for(int x=0;x<f.width;x+=2){
            const auto c=f.pixels[size_t(y)*f.width+x];
            const int r=c&255,g=(c>>8)&255,b=(c>>16)&255;
            const int hi=std::max({r,g,b}),lo=std::min({r,g,b});
            if(!(c>>24)||hi<=100||hi-lo<=45)continue;
            if((step++%8)==0)samples.push_back({x,y,c});
        }
        std::vector<Placement> candidates;
        // Permit the rightmost copy to extend off the authored atlas.
        // At least half the source width and 20 samples must be visible.
        for(int y=-first;y<=a.height-last;++y)for(int x=0;x<=a.width-f.width/2;++x){
            unsigned total=0,matched=0;
            for(const auto& s:samples){
                if(x+s.x>=a.width)continue;
                ++total;
                matched+=a.pixels[size_t(y+s.y)*a.width+x+s.x]==s.pixel;
            }
            if(total>=20&&matched*100>=total*90)candidates.push_back({x,y,first,last,matched});
        }
        std::sort(candidates.begin(),candidates.end(),[](const auto& l,const auto& r){return l.matches>r.matches;});
        for(const auto& p:candidates){
            bool duplicate=false;
            for(const auto& q:crowd_)if(q.first==p.first&&
                p.x>=q.x-8&&p.x<=q.x+8&&p.y>=q.y-8&&p.y<=q.y+8){duplicate=true;break;}
            if(!duplicate){
                crowd_.push_back(p);
                std::fprintf(stderr,"Big Factory crowd rows %d..%d registered at %d,%d (%u anchors)\n",
                             p.first,p.last,p.x,p.y,p.matches);
            }
        }
    }
    void BuildCrowd(){
        Register(0,52);
        Register(64,160);
        const auto& base=art_[1];const auto& ref=native_[0];
        // Learn additional backdrop colors from the authored transparency.
        // Do not key all gray shades: spectators have gray clothing and
        // native outlines. Only a color never present as authored ink is
        // eligible (the known cell key is always excluded).
        struct Votes{unsigned transparent=0,opaque=0;};
        std::map<uint32_t,Votes> votes;
        for(const auto& p:crowd_)for(int y=p.first;y<p.last;++y)for(int x=0;x<ref.width;++x){
            const int bx=p.x+x,by=p.y+y;
            if(bx<0||bx>=base.width||by<0||by>=base.height)continue;
            const auto c=ref.pixels[size_t(y)*ref.width+x];
            if(!(c>>24))continue;
            auto& v=votes[c&0xffffffu];
            if(base.pixels[size_t(by)*base.width+bx]>>24)++v.opaque;else ++v.transparent;
        }
        const auto backdrop=[&](uint32_t c){
            if(!(c>>24)||(c&0xffffffu)==0x333333u)return true;
            const auto it=votes.find(c&0xffffffu);
            return it!=votes.end()&&it->second.transparent>=8&&!it->second.opaque;
        };
        // Precompose three ground poses. Only changing native pixels are
        // replaced, leaving authored beams, rails, floor and scenery alone.
        // When a moving arm reveals the cell, restore alpha, not gray RGB.
        for(size_t n=0;n<crowdGround_.size();++n){
            auto& ground=crowdGround_[n];ground=base;
            if(!n)continue; // exact authored idle pose
            for(const auto& p:crowd_)for(int y=p.first;y<p.last;++y)for(int x=0;x<ref.width;++x){
                const int bx=p.x+x,by=p.y+y;
                if(bx<0||bx>=base.width||by<0||by>=base.height)continue;
                const size_t k=size_t(y)*ref.width+x,d=size_t(by)*base.width+bx;
                const auto before=ref.pixels[k],after=native_[n].pixels[k];
                if(before==after)continue;
                // A different opaque authored pixel is an edited rail or
                // structural detail; never paint over it with a native cell.
                const auto local=base.pixels[d];
                if((local>>24)&&local!=before)continue;
                ground.pixels[d]=backdrop(after)?0u:after;
            }
        }
        std::fprintf(stderr,"Big Factory: %zu registered spectator rows; masked native 3-pose animation\n",crowd_.size());
    }
public:
    void Clear(){art_={};native_={};crowdGround_={};crowd_.clear();foreground_.clear();}
    template<class Loader> void Load(Loader load){
        Clear();
        const std::string root="../cps1_extractor/exports/sf2hf/stages/06_Zangief/";
        for(unsigned i=0;i<art_.size();++i){
            const auto path=root+"zs_scroll"+std::to_string(i+1)+".png";
            auto& a=art_[i];a=load(path);
            if(!a.Valid()||a.width!=ArtW||a.height!=ArtH)
                throw std::runtime_error("Big Factory expects authored 1024x512 PNG: "+path);
        }
        for(unsigned n=0;n<native_.size();++n){
            char file[64];std::snprintf(file,sizeof(file),"actors/001/native_fight_%03u.png",n);
            auto& a=native_[n];a=load(root+file);
            if(!a.Valid()||a.width!=128||a.height!=160)
                throw std::runtime_error("Big Factory missing native spectator pose: "+std::string(file));
        }
        BuildCrowd();
        std::fprintf(stderr,"Big Factory: 3 authored scrolls loaded; zero bottom padding\n");
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned elapsed,bool victory,unsigned victoryElapsed){
        const size_t pose=((victory?victoryElapsed/6u:elapsed/12u)%3u);
        for(int layer=3;layer>=2;--layer){
            const auto& a=layer==2?crowdGround_[pose]:art_[size_t(layer-1)];
            const int left=X(a.width,x,layer==3?45:100),top=Y(a.height,y);
            StageBlit(dst,W,H,a,{0,0,a.width,a.height},{left,top,a.width,a.height});
        }
        // Exact source alpha, composited after native fighters/FX by the
        // existing foreground pass; custom HC HUD remains above it.
        foreground_.assign(size_t(W)*H,0u);
        const auto& a=art_[0];
        const int left=X(a.width,x,100),top=Y(a.height,y);
        for(int py=std::max(0,top);py<std::min(H,top+a.height);++py)
            for(int px=std::max(0,left);px<std::min(W,left+a.width);++px)
                foreground_[size_t(py)*W+px]=a.pixels[size_t(py-top)*a.width+px-left];
    }
    const uint32_t* ForegroundLine(int line)const{
        if(line<0||line>=H||foreground_.size()!=size_t(W)*H)return nullptr;
        return foreground_.data()+size_t(line)*W;
    }
};
}
