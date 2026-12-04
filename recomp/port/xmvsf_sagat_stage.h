// Ayutthaya Ruins: four authored CPS1 layers, continuous pixel-warped sky.
#pragma once
#include "xmvsf_stage_raster.h"
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <string>

namespace port::xmvsf_home::sagat_stage {
constexpr int W=384,H=224,ArtW=1024,ArtH=512;
inline constexpr int X(int camera,int rate){
    // Center-register slower planes; the ground retains the native
    // right-registered 768-pixel collision world.
    return -448-(std::clamp(camera,0,384)-192)*rate/100;
}
inline constexpr int Y(int camera){return H-ArtH+256-std::clamp(camera,-14,256);}
static_assert(X(0,100)==-256&&X(384,100)==-640&&Y(256)+ArtH==H);
static_assert(X(0,45)==-362&&X(384,45)==-534);
inline int Wrap(int n,int period){const int k=n%period;return k<0?k+period:k;}
inline double Smooth(double x){return x*x*(3.0-2.0*x);}
inline uint32_t Hash(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x;
}
// Periodic coherent noise in source coordinates: no seam in the warp.
inline double Noise(int x,int y,unsigned t,int period,unsigned salt){
    constexpr int Cell=24,Time=100;
    const int nx=std::max(2,(period+Cell-1)/Cell);
    const double u=double(Wrap(x,period))*nx/period;
    const int ix=int(u),iy=(y-Wrap(y,Cell))/Cell;
    const unsigned it=t/Time;
    const double fx=Smooth(u-ix),fy=Smooth(double(Wrap(y,Cell))/Cell),
                 ft=Smooth(double(t%Time)/Time);
    const auto at=[&](int dx,int dy,unsigned dt){
        return double(Hash(uint32_t(Wrap(ix+dx,nx))*0x9e3779b9u^
                           uint32_t(iy+dy)*0x85ebca6bu^(it+dt)*0xc2b2ae35u^salt)&65535u)/32767.5-1.0;
    };
    const auto plane=[&](unsigned dt){
        const double a=at(0,0,dt),b=at(1,0,dt),c=at(0,1,dt),d=at(1,1,dt);
        return (a+(b-a)*fx)*(1-fy)+(c+(d-c)*fx)*fy;
    };
    return plane(0)*(1-ft)+plane(1)*ft;
}
template<class Image> class State {
    std::array<Image,4> art_{};
    int skyX_=0,skyY_=0,skyW_=0,skyH_=0;
    void SkyBounds(){
        const auto& a=art_[3];int x0=a.width,y0=a.height,x1=-1,y1=-1;
        for(int y=0;y<a.height;++y)for(int x=0;x<a.width;++x)
            if(a.pixels[size_t(y)*a.width+x]>>24){
                x0=std::min(x0,x);y0=std::min(y0,y);
                x1=std::max(x1,x);y1=std::max(y1,y);
            }
        if(x1<x0||y1<y0)throw std::runtime_error("Ayutthaya sky is empty");
        skyX_=x0;skyY_=y0;skyW_=x1-x0+1;skyH_=y1-y0+1;
        std::fprintf(stderr,"Ayutthaya cloud repeat: %d,%d %dx%d\n",skyX_,skyY_,skyW_,skyH_);
    }
    void Clouds(std::vector<uint32_t>& dst,int cameraX,int cameraY,unsigned t)const{
        const auto& a=art_[3];
        const int left=X(cameraX,12),top=Y(cameraY);
        // Rightward travel, one native pixel per ten frames.
        const int drift=int((t/10u)%unsigned(skyW_));
        constexpr int cell=8,nx=W/cell+1,ny=H/cell+1;
        struct Vec{double x,y;};std::array<Vec,nx*ny> flow{};
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){
            const int wx=i*cell-left-skyX_-drift,wy=j*cell-top;
            // Long horizontal wisps and restrained vertical billowing.
            // Keep the lower cloud bank nearly aligned to the horizon.
            const double strength=0.25+0.75*std::clamp(double(skyY_+skyH_-1-wy)/100.0,0.0,1.0);
            flow[size_t(j)*nx+i]={3.5*strength*Noise(wx,wy,t,skyW_,0x21cafe01u),
                                 1.5*strength*Noise(wx,wy,t,skyW_,0x9e38bb1du)};
        }
        for(int py=0;py<H;++py)for(int px=0;px<W;++px){
            const int i=px/cell,j=py/cell;
            const double fx=double(px%cell)/cell,fy=double(py%cell)/cell;
            const auto& p=flow[size_t(j)*nx+i];const auto& q=flow[size_t(j)*nx+i+1];
            const auto& r=flow[size_t(j+1)*nx+i];const auto& s=flow[size_t(j+1)*nx+i+1];
            const auto mix=[&](double a,double b,double c,double d){return (a+(b-a)*fx)*(1-fy)+(c+(d-c)*fx)*fy;};
            const int sx=skyX_+Wrap(px-left-skyX_-drift+int(std::lround(mix(p.x,q.x,r.x,s.x))),skyW_);
            const int sy=std::clamp(py-top+int(std::lround(mix(p.y,q.y,r.y,s.y))),skyY_,skyY_+skyH_-1);
            auto c=a.pixels[size_t(sy)*a.width+sx];
            // Avoid transparent atlas padding; preserve the cloud palette
            // and use nearest-neighbor sampling throughout.
            if(!(c>>24)){
                for(int d=1;d<skyH_;++d){
                    const int yy=std::max(skyY_,sy-d);
                    c=a.pixels[size_t(yy)*a.width+sx];
                    if(c>>24||yy==skyY_)break;
                }
            }
            dst[size_t(py)*W+px]=(c>>24)?(c|0xff000000u):0xfff5edb6u;
        }
    }
public:
    void Clear(){art_={};skyX_=skyY_=skyW_=skyH_=0;}
    template<class Loader> void Load(Loader load){
        Clear();
        const std::string root="../cps1_extractor/exports/sf2hf/stages/09_Sagat/";
        for(unsigned n=0;n<art_.size();++n){
            char file[96];std::snprintf(file,sizeof(file),"sagatstage_%04u_scroll%u.png",n,n+1);
            auto& a=art_[n];a=load(root+file);
            if(!a.Valid()||a.width!=ArtW||a.height!=ArtH)
                throw std::runtime_error("Ayutthaya expects authored 1024x512 PNG: "+std::string(file));
        }
        SkyBounds();
        std::fprintf(stderr,"Ayutthaya Ruins: ground 100%%, grass 75%%, buildings 45%%, sky 12%%, zero bottom offset\n");
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned t){
        Clouds(dst,x,y,t);
        constexpr int rates[]={100,75,45};
        for(int layer=2;layer>=0;--layer){
            const auto& a=art_[size_t(layer)];
            StageBlit(dst,W,H,a,{0,0,ArtW,ArtH},{X(x,rates[layer]),Y(y),ArtW,ArtH});
        }
    }
};
}
