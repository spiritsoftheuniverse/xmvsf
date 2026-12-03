// Blanka: right-anchored authored layers, native crowd patches, procedural sky.
#pragma once
#include "xmvsf_stage_raster.h"
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>
namespace port::xmvsf_home::blanka_fx {
// The edited spectators/boardwalk meet at authored Y=407, 64px
// above the bottom. Native ground reference is 40px above the bottom.
// Lower the whole scene 24px; restrict upward travel by exactly the
// same amount, so the tree and scenery never expose their upper edge.
inline constexpr int BottomPad=24;
inline constexpr int CameraMin=9+BottomPad;
inline constexpr int LayerX(int width,int camera){return 768-width-std::clamp(camera,0,384);}
inline constexpr int LayerY(int height,int camera){return 480-height+BottomPad-std::clamp(camera,CameraMin,256);}
inline int Wrap(int x,int w){const int n=x%w;return n<0?n+w:n;}
inline double Smooth(double a){a=std::clamp(a,0.0,1.0);return a*a*(3.0-2.0*a);}
inline double CloudSpeed(double y){return 0.62+(0.15-0.62)*Smooth((y-183.0)/64.0);}
struct Flow{double x,y;};
inline Flow Curl(double x,double y,double t){
    // Analytic curl of a time-varying multiscale stream function, periodic
    // across the 1024px sky. Strongest around the central blue gradient.
    constexpr double k=6.283185307179586/1024.0;
    const double p=x*k,q=y*k,m=4*p-6*q-t*0.007;
    const double a=9*p+13*q+t*0.011+0.55*std::sin(m);
    const double b=17*p-21*q-t*0.017,c=31*p+27*q+t*0.009;
    const double ca=std::cos(a),cb=std::cos(b),cc=std::cos(c),cm=std::cos(m);
    const double band=0.35+0.65*std::exp(-((y-215.0)*(y-215.0))/(88.0*88.0));
    return {band*6.5*(ca*(13-3.3*cm)/13.0-cb*0.52+cc*0.24),
            band*4.0*(-ca*(9+2.2*cm)/13.0-cb*0.42-cc*0.27)};
}
inline size_t Pose(const std::vector<unsigned>& ticks,unsigned elapsed,bool victory){
    if(ticks.empty())return 0;
    const auto duration=[&](unsigned n){return std::max(1u,victory?n/3u:n);};
    unsigned cycle=0;for(auto n:ticks)cycle+=duration(n);
    elapsed%=cycle;
    for(size_t n=0;n<ticks.size();++n){const auto d=duration(ticks[n]);if(elapsed<d)return n;elapsed-=d;}
    return 0;
}
inline bool Same(uint32_t a,uint32_t b){return a==b||(!(a>>24)&&!(b>>24));}
template<class Image> class State{
    static constexpr int W=384,H=224;
    const std::string root_="../cps1_extractor/exports/sf2hf/stages/02_Blanka/";
    struct Clip{std::vector<Image> frames;std::vector<unsigned> ticks;};
    struct Actor{int layer=0,x=0,y=0;Clip fight,win;std::vector<uint8_t> mask;};
    struct Prop{Image img;int x,y;};
    std::array<Image,3> art_;
    std::array<Image,2> scratch_;
    std::vector<Actor> actors_;
    std::vector<Prop> props_;
    int skyBottom_=0;
    template<class Loader> Clip ReadClip(Loader& load,const std::string& id,const char* state,std::initializer_list<unsigned> ticks){
        Clip clip;clip.ticks.assign(ticks);
        for(size_t n=0;n<clip.ticks.size();++n){
            char file[80];std::snprintf(file,sizeof(file),"actors/%s/native_%s_%03zu.png",id.c_str(),state,n);
            auto a=load(root_+file);if(!a.Valid())throw std::runtime_error("Blanka actor image missing");
            clip.frames.push_back(std::move(a));
        }
        return clip;
    }
    void Register(Actor a){
        const auto& base=art_[size_t(a.layer-1)];const auto& ref=a.fight.frames.front();
        if(a.x<0||a.y<0||a.x+ref.width>base.width||a.y+ref.height>base.height)
            throw std::runtime_error("Blanka actor outside authored layer");
        for(const auto* clip:{&a.fight,&a.win})for(const auto& img:clip->frames)
            if(img.width!=ref.width||img.height!=ref.height)throw std::runtime_error("Blanka actor frame dimensions");
        a.mask.resize(ref.pixels.size());unsigned hits=0,total=0;
        for(int yy=0;yy<ref.height;++yy)for(int xx=0;xx<ref.width;++xx){
            const size_t i=size_t(yy)*ref.width+xx;
            const auto p=base.pixels[size_t(a.y+yy)*base.width+a.x+xx],q=ref.pixels[i];
            const bool same=Same(p,q);if(q>>24){++total;hits+=same;}
            // Do not restore pixels removed/repainted by the author.
            a.mask[i]=uint8_t(same);
        }
        if(!total||hits*100u<total*55u)throw std::runtime_error("Blanka actor registration mismatch");
        std::fprintf(stderr,"Blanka actor layer %d at %d,%d: %u/%u native opaque pixels match\n",a.layer,a.x,a.y,hits,total);
        actors_.push_back(std::move(a));
    }
    void PaintSky(std::vector<uint32_t>& dst,int cameraX,int cameraY,unsigned elapsed)const{
        const auto& a=art_[0];const int top=LayerY(a.height,cameraY);
        const int left=LayerX(a.width,384)+(384-std::clamp(cameraX,0,384))/4;
        constexpr int cell=8,nx=W/cell+1,ny=H/cell+1;
        std::array<Flow,nx*ny> flow{};
        // Interpolate the curl vectors, not colors, preserving sharp pixels.
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){
            const double y=j*cell-top,drift=std::fmod(double(elapsed)*CloudSpeed(y),double(a.width));
            flow[size_t(j)*nx+i]=Curl(i*cell-left-drift,y,elapsed);
        }
        for(int py=0;py<H;++py){
            const double y=py-top,drift=std::fmod(double(elapsed)*CloudSpeed(y),double(a.width));
            const int j=py/cell;const double fy=double(py%cell)/cell;
            for(int px=0;px<W;++px){
                const int i=px/cell;const double fx=double(px%cell)/cell;
                const auto& f00=flow[size_t(j)*nx+i];const auto& f10=flow[size_t(j)*nx+i+1];
                const auto& f01=flow[size_t(j+1)*nx+i];const auto& f11=flow[size_t(j+1)*nx+i+1];
                const auto interp=[&](double p,double q,double r,double s){return (p+(q-p)*fx)*(1-fy)+(r+(s-r)*fx)*fy;};
                const int sx=Wrap(int(std::lround(px-left-drift+interp(f00.x,f10.x,f01.x,f11.x))),a.width);
                const int sy=std::clamp(int(std::lround(y+interp(f00.y,f10.y,f01.y,f11.y))),0,skyBottom_);
                uint32_t c=a.pixels[size_t(sy)*a.width+sx];
                if(!(c>>24))c=0xffff9922u;
                StageBlend(dst[size_t(py)*W+px],c,255,255);
            }
        }
    }
public:
    void Clear(){art_={};scratch_={};actors_.clear();props_.clear();skyBottom_=0;}
    template<class Loader> void Load(Loader load){
        Clear();
        for(unsigned i=0;i<3;++i){
            art_[i]=load(root_+"scroll"+std::to_string(i+1)+".png");
            if(art_[i].width!=1024||art_[i].height!=471)throw std::runtime_error("Blanka expects authored 1024x471 scrolls");
        }
        const auto& sky=art_[0];
        for(int y=0;y<sky.height;++y){
            const auto first=sky.pixels.begin()+size_t(y)*sky.width;
            if(std::any_of(first,first+sky.width,[](uint32_t p){return (p>>24)!=0;}))skyBottom_=y;
        }
        const auto AddActor=[&](const std::string& id,int layer,int x,int y,std::initializer_list<unsigned> fight,std::initializer_list<unsigned> win){
            Actor a;a.layer=layer;a.x=x;a.y=y;a.fight=ReadClip(load,id,"fight",fight);a.win=ReadClip(load,id,"round_over",win);
            if(id=="001"){Actor repeat=a;repeat.x=256;Register(std::move(repeat));}
            Register(std::move(a));
        };
        AddActor("001",2,512,311,{80,10,10,10,10,10},{8,8});
        AddActor("002",2,368,311,{120,10,10,10,10,10},{8,8});
        AddActor("003",3,544,311,{92,12,12,12,12,12,12,12},{8,8,8,8});
        AddActor("004",3,736,343,{40,12},{10,10});
        AddActor("005",3,800,343,{60,12,12,40,12,12},{12,12,12});
        AddActor("006",3,832,343,{32,12,12,12},{12,12});
        AddActor("007",3,864,375,{80,12,12,12},{12,12,12,12});
        AddActor("008",3,864,343,{71,12,12,12},{12,12,12,12});
        AddActor("009",3,896,343,{65,12,12,12,30,12,12,12},{12,12,12,12});
        constexpr int positions[8][2]={{544,407},{720,407},{784,407},{896,407},{520,379},{704,379},{376,427},{920,427}};
        for(unsigned n=0;n<8;++n){
            char file[32];std::snprintf(file,sizeof(file),"static_prop_%03u.png",n+10);
            props_.push_back({load(root_+file),positions[n][0],positions[n][1]});
        }
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned elapsed,bool victory,unsigned winElapsed){
        PaintSky(dst,x,y,elapsed);
        for(unsigned layer=2;layer<=3;++layer){
            auto& a=scratch_[layer-2];a=art_[layer-1];
            for(const auto& actor:actors_)if(actor.layer==int(layer)){
                const auto& clip=victory?actor.win:actor.fight;
                const auto& frame=clip.frames[Pose(clip.ticks,victory?winElapsed:elapsed,victory)];
                for(int yy=0;yy<frame.height;++yy)for(int xx=0;xx<frame.width;++xx){
                    const size_t i=size_t(yy)*frame.width+xx;
                    if(actor.mask[i])a.pixels[size_t(actor.y+yy)*a.width+actor.x+xx]=frame.pixels[i];
                }
            }
            StageBlit(dst,W,H,a,{0,0,a.width,a.height},{LayerX(a.width,x),LayerY(a.height,y),a.width,a.height});
        }
        for(const auto& prop:props_){
            const auto& a=prop.img;
            StageBlit(dst,W,H,a,{0,0,a.width,a.height},{LayerX(1024,x)+prop.x,LayerY(471,y)+prop.y,a.width,a.height});
        }
    }
};
}
