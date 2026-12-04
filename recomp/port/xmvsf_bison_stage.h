// Temple Hideout: authored four-plane CPS1 scene, native crowd and red cloud FX.
#pragma once
#include "xmvsf_stage_raster.h"
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>

namespace port::xmvsf_home::bison_stage {
constexpr int W=384,H=224,ArtW=1024,ArtH=512;
constexpr int X(int camera,int rate){
    return W-ArtW+(384-std::clamp(camera,0,384))*rate/100;
}
constexpr int Y(int camera){return H-ArtH+256-std::clamp(camera,-14,256);}
static_assert(X(0,100)==-256&&X(384,100)==-640&&Y(256)+ArtH==H);
inline int Wrap(int n,int period){const int k=n%period;return k<0?k+period:k;}
inline double Smooth(double x){x=std::clamp(x,0.0,1.0);return x*x*(3.0-2.0*x);}
inline uint32_t Hash(uint32_t x){
    x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return x;
}
inline double Noise(int x,int y,unsigned t,unsigned salt){
    constexpr int Cell=20,Time=90;
    const auto floorDiv=[](int a,int b){return (a-Wrap(a,b))/b;};
    const int ix=floorDiv(x,Cell),iy=floorDiv(y,Cell);
    const unsigned it=t/Time;
    const double fx=Smooth(double(Wrap(x,Cell))/Cell),fy=Smooth(double(Wrap(y,Cell))/Cell),
                 ft=Smooth(double(t%Time)/Time);
    const auto at=[&](int dx,int dy,unsigned dt){
        return double(Hash(uint32_t(ix+dx)*0x9e3779b9u^
                           uint32_t(iy+dy)*0x85ebca6bu^(it+dt)*0xc2b2ae35u^salt)&65535u)/32767.5-1.0;
    };
    const auto plane=[&](unsigned dt){
        const double a=at(0,0,dt),b=at(1,0,dt),c=at(0,1,dt),d=at(1,1,dt);
        return (a+(b-a)*fx)*(1-fy)+(c+(d-c)*fx)*fy;
    };
    return plane(0)*(1-ft)+plane(1)*ft;
}
inline size_t Pose(const std::vector<unsigned>& ticks,unsigned t){
    unsigned total=0;for(auto n:ticks)total+=n;
    if(!total)return 0;
    t%=total;
    for(size_t i=0;i<ticks.size();++i){if(t<ticks[i])return i;t-=ticks[i];}
    return 0;
}
inline bool Same(uint32_t a,uint32_t b){return a==b||(!(a>>24)&&!(b>>24));}
template<class Image> class State {
    const std::string root_="../cps1_extractor/exports/sf2hf/stages/08_M_Bison/";
    struct Clip{std::vector<Image> frames;std::vector<unsigned> ticks;};
    struct Actor{
        int id=0,x=0,y=0;
        Clip fight,win;
        std::vector<uint8_t> mask;
        std::vector<uint32_t> backing;
    };
    std::array<Image,4> art_{};
    Image crowd_{};
    std::vector<Actor> actors_;
    int cloudX_=0,cloudY_=0,cloudW_=0,cloudH_=0,redLo_=0,redHi_=255;
    template<class Loader> Clip Read(Loader& load,int id,const char* state,
                                     int w,int h,std::initializer_list<unsigned> ticks){
        Clip c;c.ticks.assign(ticks);
        for(unsigned n=0;n<c.ticks.size();++n){
            char file[96];std::snprintf(file,sizeof(file),"actors/%03d/native_%s_%03u.png",id,state,n);
            auto f=load(root_+file);
            if(!f.Valid()||f.width!=w||f.height!=h)
                throw std::runtime_error("Temple Hideout invalid native crowd frame: "+std::string(file));
            c.frames.push_back(std::move(f));
        }
        return c;
    }
    void Register(Actor& a){
        const auto& ref=a.fight.frames.front();const auto& base=art_[0];
        const int w=ref.width,h=ref.height;
        if(a.x<0||a.y<0||a.x+w>ArtW||a.y+h>ArtH)
            throw std::runtime_error("Temple Hideout crowd placement outside atlas");
        const auto authored=[&](int x,int y){return base.pixels[size_t(a.y+y)*ArtW+a.x+x];};
        const auto native=[&](int x,int y){return ref.pixels[size_t(y)*w+x];};
        std::vector<uint8_t> matched(ref.pixels.size(),0);
        unsigned ink=0,hits=0,owned=0;
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            if(!(native(x,y)>>24))continue;
            ++ink;
            if(native(x,y)==authored(x,y)){matched[size_t(y)*w+x]=1;++hits;}
        }
        if(!ink||hits*100u<ink*55u){
            std::fprintf(stderr,"Temple Hideout actor %d registration rejected: %u/%u\n",a.id,hits,ink);
            return;
        }
        a.mask.assign(ref.pixels.size(),0);a.backing.assign(ref.pixels.size(),0);
        for(int y=0;y<h;++y)for(int x=0;x<w;++x){
            const size_t k=size_t(y)*w+x;
            const uint32_t before=native(x,y);
            bool changed=false;
            for(const auto* clip:{&a.fight,&a.win})for(const auto& f:clip->frames)
                changed|=!Same(before,f.pixels[k]);
            if(!changed)continue;
            if(before>>24){
                // Native opaque ink must match the authored resting pixel.
                // In particular, never replace edits to the right crowd.
                if(!matched[k])continue;
            }else{
                // Permit moving silhouettes to extend onto the local
                // backdrop, but not across differently edited spectators.
                int good=65,bad=65;
                for(int yy=std::max(0,y-8);yy<std::min(h,y+9);++yy)
                    for(int xx=std::max(0,x-8);xx<std::min(w,x+9);++xx){
                        if(!(native(xx,yy)>>24))continue;
                        const int d=(xx-x)*(xx-x)+(yy-y)*(yy-y);
                        if(matched[size_t(yy)*w+xx])good=std::min(good,d);
                        else bad=std::min(bad,d);
                    }
                if(good>=65||good>bad)continue;
            }
            a.mask[k]=1;++owned;
            // A transparent native patch exposes the authored backdrop,
            // not a black rectangular cell. The new backing underneath a
            // moving limb is reconstructed from the nearest visible local
            // backdrop in the original resting artwork.
            uint32_t back=authored(x,y);
            if(before>>24){
                int best=0x7fffffff;
                for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){
                    if(native(xx,yy)>>24)continue;
                    const int dx=xx-x,dy=yy-y,d=dx*dx+dy*dy;
                    if(d<best){best=d;back=authored(xx,yy);}
                }
            }
            a.backing[k]=back;
        }
        std::fprintf(stderr,"Temple Hideout actor %d at %d,%d: %u/%u ink matched, %u animated pixels\n",
                     a.id,a.x,a.y,hits,ink,owned);
    }
    void Crowd(unsigned t,bool victory,unsigned wt){
        crowd_=art_[0];
        for(const auto& a:actors_){
            if(a.mask.empty())continue;
            const auto& clip=victory?a.win:a.fight;
            const auto& f=clip.frames[Pose(clip.ticks,victory?wt:t)];
            for(int y=0;y<f.height;++y)for(int x=0;x<f.width;++x){
                const size_t k=size_t(y)*f.width+x;
                if(!a.mask[k])continue;
                const auto c=f.pixels[k];
                crowd_.pixels[size_t(a.y+y)*ArtW+a.x+x]=(c>>24)?c:a.backing[k];
            }
        }
    }
    void CloudBounds(){
        const auto& a=art_[3];int x0=ArtW,y0=ArtH,x1=-1,y1=-1;
        std::array<unsigned,256> hist{};unsigned total=0;
        for(int y=0;y<a.height;++y)for(int x=0;x<a.width;++x){
            const auto c=a.pixels[size_t(y)*a.width+x];
            if(!(c>>24))continue;
            x0=std::min(x0,x);y0=std::min(y0,y);x1=std::max(x1,x);y1=std::max(y1,y);
            ++hist[c&255u];++total;
        }
        if(!total)throw std::runtime_error("Temple Hideout cloud plane empty");
        cloudX_=x0;cloudY_=y0;cloudW_=x1-x0+1;cloudH_=y1-y0+1;
        const auto quantile=[&](unsigned percentile){
            unsigned count=0;
            for(int i=0;i<256;++i){count+=hist[size_t(i)];if(count*100u>=total*percentile)return i;}
            return 255;
        };
        redLo_=quantile(3);redHi_=quantile(97);
        std::fprintf(stderr,"Temple Hideout cloud repeat %d,%d %dx%d, red range %d..%d\n",
                     cloudX_,cloudY_,cloudW_,cloudH_,redLo_,redHi_);
    }
    uint32_t RedSwap(uint32_t c,int sx,int sy,double phase)const{
        // Ordered CPS-style pixel dither keeps cloud contrast visible
        // through the midpoint of the slow light/dark palette exchange.
        constexpr int bayer[4][4]={{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}};
        const double blend=std::clamp(phase*16.0-bayer[Wrap(sy,4)][Wrap(sx,4)],0.0,1.0);
        const int r=c&255u,g=(c>>8)&255u,b=(c>>16)&255u;
        const int inverse=std::clamp(redLo_+redHi_-r,0,255);
        const int rr=int(std::lround(r+(inverse-r)*blend));
        const auto tint=[&](int ch){return std::clamp(int(std::lround(double(ch)*rr/std::max(1,r))),0,255);};
        return 0xff000000u|uint32_t(rr)|(uint32_t(tint(g))<<8)|(uint32_t(tint(b))<<16);
    }
    void Clouds(std::vector<uint32_t>& dst,int x,int y,unsigned t)const{
        const auto& a=art_[3];
        const int left=X(x,15),top=Y(y);
        // Positive drift moves the picture to the right (inverse lookup).
        // Integer pixel motion at 1px/8 frames, wrapping the actual art.
        const int drift=int((t/8u)%unsigned(cloudW_));
        constexpr unsigned Cycle=14u*60u;
        const double phase=0.5-0.5*std::cos(6.283185307179586*double(t%Cycle)/Cycle);
        constexpr int cell=8,nx=W/cell+1,ny=H/cell+1;
        struct Vec{double x,y;};std::array<Vec,nx*ny> flow{};
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){
            const int wx=i*cell-left-drift,wy=j*cell-top;
            flow[size_t(j)*nx+i]={2.6*Noise(wx,wy,t,0x12345678u),
                                 1.5*Noise(wx,wy,t,0x5bd1e995u)};
        }
        for(int py=0;py<H;++py)for(int px=0;px<W;++px){
            const int i=px/cell,j=py/cell;
            const double fx=double(px%cell)/cell,fy=double(py%cell)/cell;
            const auto &p=flow[size_t(j)*nx+i],&q=flow[size_t(j)*nx+i+1],
                       &r=flow[size_t(j+1)*nx+i],&s=flow[size_t(j+1)*nx+i+1];
            const auto mix=[&](double a,double b,double c,double d){return (a+(b-a)*fx)*(1-fy)+(c+(d-c)*fx)*fy;};
            const int sx=cloudX_+Wrap(px-left-cloudX_-drift+int(std::lround(mix(p.x,q.x,r.x,s.x))),cloudW_);
            const int sy=std::clamp(py-top+int(std::lround(mix(p.y,q.y,r.y,s.y))),cloudY_,cloudY_+cloudH_-1);
            const auto c=a.pixels[size_t(sy)*a.width+sx];
            if(c>>24)dst[size_t(py)*W+px]=RedSwap(c,sx,sy,phase);
        }
    }
public:
    void Clear(){art_={};crowd_={};actors_.clear();cloudX_=cloudY_=cloudW_=cloudH_=0;redLo_=0;redHi_=255;}
    template<class Loader> void Load(Loader load){
        Clear();
        constexpr const char* names[]={"bs_0000_scroll1.png","bs_0001_scroll2.png",
                                       "bs_0002_scroll3.png","bs_0003_scroll4.png"};
        for(unsigned n=0;n<art_.size();++n){
            auto& a=art_[n];a=load(root_+names[n]);
            if(!a.Valid()||a.width!=ArtW||a.height!=ArtH)
                throw std::runtime_error("Temple Hideout expects authored 1024x512 PNG: "+std::string(names[n]));
        }
        CloudBounds();
        const auto add=[&](int id,int x,int y,int w,int h,
                           std::initializer_list<unsigned> f,std::initializer_list<unsigned> v){
            Actor a;a.id=id;a.x=x;a.y=y;a.fight=Read(load,id,"fight",w,h,f);
            a.win=Read(load,id,"round_over",w,h,v);Register(a);actors_.push_back(std::move(a));
        };
        // Measured exact native frame registration in bs_0000_scroll1:
        // original atlas coordinates plus 15 pixels vertically.
        add(0,448,399,32,64,{10,10,12},{6,7});
        add(1,480,399,32,64,{7,11,12},{6,7});
        add(2,736,367,64,96,{13,10,9},{10,11});
        add(5,416,399,32,64,{60,12,90,11},{10,8});
        // No statue actors, debris, statue-breaking triggers, or their
        // associated crowd reactions (003/004/006/007). Authored statues stay.
        std::fprintf(stderr,"Temple Hideout: 4 planes, 4 native crowd regions, immutable statues\n");
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned t,bool win,unsigned wt){
        Clouds(dst,x,y,t);
        Crowd(t,win,wt);
        const int top=Y(y);
        for(int layer=3;layer>=1;--layer){
            const auto& a=layer==1?crowd_:art_[size_t(layer-1)];
            const int left=X(x,layer==3?45:100);
            StageBlit(dst,W,H,a,{0,0,ArtW,ArtH},{left,top,ArtW,ArtH});
        }
    }
};
}
