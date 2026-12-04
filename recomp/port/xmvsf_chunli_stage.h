// Shopping District: verified authored CPS1 layers, native actors and post-HUD fog.
#pragma once
#include "xmvsf_stage_raster.h"
#include "xmvsf_stage_flash.h"
#include <array>
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <vector>
namespace port::xmvsf_home::chun_fx {
constexpr int W=384,H=224,CameraMin=-14;
inline constexpr int X(int width,int camera,int rate){return W-width+(384-std::clamp(camera,0,384))*rate/100;}
inline constexpr int Y(int height,int camera){return 480-height-std::clamp(camera,CameraMin,256);}
inline unsigned Pose(const std::vector<unsigned>& ticks,unsigned t,bool win){
    const auto dur=[&](unsigned n){return std::max(1u,win?n/3:n);};
    unsigned cycle=0;for(auto n:ticks)cycle+=dur(n);
    if(!cycle)return 0;
    t%=cycle;
    for(unsigned i=0;i<ticks.size();++i){auto n=dur(ticks[i]);if(t<n)return i;t-=n;}
    return 0;
}
inline bool Same(uint32_t a,uint32_t b){return a==b||(!(a>>24)&&!(b>>24));}
inline double Smooth(double a){a=std::clamp(a,0.0,1.0);return a*a*(3-2*a);}
inline int Wrap(int x,int w){int n=x%w;return n<0?n+w:n;}
template<class Image> class State{
    const std::string root_="../cps1_extractor/exports/sf2hf/stages/05_Chun_Li/";
    struct Clip{std::vector<Image> images;std::vector<unsigned> ticks;};
    struct Actor{int layer,x,y;Clip fight,win;std::vector<uint8_t> mask;};
    std::array<Image,3> art_;
    std::array<Image,2> scratch_;
    std::vector<Actor> actors_;
    std::array<std::array<Image,6>,3> riders_;
    std::array<std::array<Image,8>,3> heads_;
    std::array<Image,2> loose_;
    struct RiderPass {
        unsigned spawn=~0u,previousAge=0,liftAge=~0u;
        int previousCenter=0;
        bool wheelieDecided=false;
    };
    std::array<RiderPass,8> passes_{};
    unsigned lastRiderTime_=~0u;
    uint64_t wheelieAttempts_=0,wheelieSuccesses_=0;
    std::vector<uint32_t> fog_;
    template<class Loader> Clip Read(Loader& load,int id,const char* state,std::initializer_list<unsigned> ticks){
        Clip c;c.ticks.assign(ticks);
        for(unsigned n=0;n<c.ticks.size();++n){
            char file[96];std::snprintf(file,sizeof(file),"actors/%03d/native_%s_%03u.png",id,state,n);
            auto f=load(root_+file);if(!f.Valid())throw std::runtime_error("Chun native actor frame missing");
            c.images.push_back(std::move(f));
        }
        return c;
    }
    void Register(Actor a,int id){
        const auto& base=art_[size_t(a.layer-1)];const auto& ref=a.fight.images.front();
        if(a.x<0||a.y<0||a.x+ref.width>base.width||a.y+ref.height>base.height)
            throw std::runtime_error("Chun actor registration bounds");
        for(const auto* clip:{&a.fight,&a.win})for(const auto& f:clip->images)
            if(f.width!=ref.width||f.height!=ref.height)throw std::runtime_error("Chun native clip dimension mismatch");
        unsigned hits=0,total=0,owned=0;
        a.mask.resize(ref.pixels.size());
        for(int yy=0;yy<ref.height;++yy)for(int xx=0;xx<ref.width;++xx){
            const size_t i=size_t(yy)*ref.width+xx;
            const auto p=ref.pixels[i],local=base.pixels[size_t(a.y+yy)*base.width+a.x+xx];
            if(p>>24){++total;hits+=p==local;}
            bool changes=false;
            for(const auto* clip:{&a.fight,&a.win})for(const auto& f:clip->images)changes|=!Same(f.pixels[i],p);
            // Only native changing pixels at verified registration. Keep
            // author edits, transparent cutouts, and duplicated pink shop.
            if(changes&&Same(local,p)){a.mask[i]=1;++owned;}
        }
        if(!total||hits*100u<total*95u||!owned)throw std::runtime_error("Chun native actor registration mismatch");
        std::fprintf(stderr,"Chun actor %d layer %d at %d,%d: %u/%u match, %u animated pixels\n",id,a.layer,a.x,a.y,hits,total,owned);
        actors_.push_back(std::move(a));
    }
    // Separate only the hanging food pixels from the original authored
    // shop. Never warp the rectangular scenery or sample the moving crowd.
    static bool ChickenInk(uint32_t c){
        const int r=int(c&255),g=int((c>>8)&255),b=int((c>>16)&255);
        return (c>>24)&&r>=g+9&&r>=b+12&&g>=b;
    }
    static bool ShopShadow(uint32_t c){
        const int r=int(c&255),g=int((c>>8)&255),b=int((c>>16)&255);
        return (c>>24)&&r<=65&&g<=65&&b<=65&&!ChickenInk(c);
    }
    void Chickens(Image& a,unsigned t)const{
        const auto& base=art_[1];
        constexpr int x0=503,x1=625,y0=332,y1=367,bw=x1-x0,bh=y1-y0;
        std::array<uint8_t,bw*bh> mask{};
        const auto at=[&](int x,int y){return base.pixels[size_t(y)*base.width+x];};
        const auto inside=[&](int x,int y){
            // The central spectator's head begins at y=363.
            return x>=x0&&x<x1&&y>=y0&&y<y1&&!(x>=545&&x<=567&&y>=362);
        };
        const auto idx=[&](int x,int y){return size_t(y-y0)*bw+x-x0;};
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
            if(!inside(x,y))continue;
            const auto c=at(x,y);
            bool ink=ChickenInk(c);
            // Enclosed neutral glints are part of the chicken, not wall.
            if(!ink&&!ShopShadow(c)&&(c>>24)){
                bool l=false,r=false;
                for(int d=1;d<=3;++d){
                    l|=inside(x-d,y)&&ChickenInk(at(x-d,y));
                    r|=inside(x+d,y)&&ChickenInk(at(x+d,y));
                }
                ink=l&&r;
            }
            mask[idx(x,y)]=uint8_t(ink);
        }
        // Prepare a clean backing only underneath silhouette pixels,
        // using the nearest existing dark shop-interior pixel on each row.
        // Other authored pixels are immutable.
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
            if(!mask[idx(x,y)])continue;
            uint32_t shadow=0xff221111u;
            bool found=false;
            for(int d=1;d<=32&&!found;++d)for(int sign:{-1,1}){
                const int q=x+d*sign;
                if(inside(q,y)&&!mask[idx(q,y)]&&ShopShadow(at(q,y))){
                    shadow=at(q,y);found=true;break;
                }
            }
            a.pixels[size_t(y)*a.width+x]=shadow;
        }
        // Move the extracted silhouettes with their top attachment fixed.
        // Write only original chicken pixels or nearby dark interior,
        // never the wall, sign, head, or any nonfood foreground detail.
        for(int y=y0;y<y1;++y)for(int x=x0;x<x1;++x){
            if(!mask[idx(x,y)])continue;
            const double phase=double(t)*0.052+(x-x0)*0.038;
            const int dx=int(std::lround(3.5*Smooth((y-y0)/23.0)*std::sin(phase)));
            const int q=x+dx;
            if(!inside(q,y)||(!mask[idx(q,y)]&&!ShopShadow(at(q,y))))continue;
            // Even a matching static shadow must not overwrite a live
            // actor pixel changed by the native clip this frame.
            const size_t k=size_t(y)*a.width+q;
            if(!mask[idx(q,y)]&&a.pixels[k]!=at(q,y))continue;
            a.pixels[k]=at(x,y);
        }
    }
    void Fog(int cameraX,int cameraY,unsigned t){
        const auto& a=art_[0];fog_.assign(size_t(W)*H,0u);
        const int left=X(a.width,cameraX,110),top=Y(a.height,cameraY);
        // Two coherent spatial waves plus smaller eddies. Warp alpha and
        // color together; fog opacity remains capped so gameplay is legible.
        const double time=double(t)*0.032;
        constexpr int cell=8,nx=W/cell+1,ny=H/cell+1;
        struct Vec{double x,y;};std::array<Vec,nx*ny> v{};
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i){
            const double x=(i*cell-left)*0.022,y=(j*cell-top)*0.027;
            v[size_t(j)*nx+i]={11*std::sin(y+time+0.7*std::sin(x*0.8-time*0.5))+4*std::sin(x*1.9+y*1.4-time*1.3),
                8*std::sin(x*0.7-y*0.5-time*0.8)+3*std::cos(x*1.4+y*1.6+time)};
        }
        for(int py=0;py<H;++py)for(int px=0;px<W;++px){
            const int i=px/cell,j=py/cell;const double fx=double(px%cell)/cell,fy=double(py%cell)/cell;
            const auto &p=v[size_t(j)*nx+i],&q=v[size_t(j)*nx+i+1],&r=v[size_t(j+1)*nx+i],&s=v[size_t(j+1)*nx+i+1];
            const auto lerp=[&](double a,double b,double c,double d){return (a+(b-a)*fx)*(1-fy)+(c+(d-c)*fx)*fy;};
            const int sy=int(std::lround(py-top+lerp(p.y,q.y,r.y,s.y)));
            if(sy<0||sy>=a.height)continue;
            const int sx=Wrap(int(std::lround(px-left+lerp(p.x,q.x,r.x,s.x))),a.width);
            const auto c=a.pixels[size_t(sy)*a.width+sx];
            const unsigned alpha=std::min(82u,c>>24);
            fog_[size_t(py)*W+px]=(c&0xffffffu)|(alpha<<24);
        }
    }
    static bool ShadowInk(uint32_t c,int y){
        // Native body frames bake the ground shadow into a distinct
        // ochre pen (RGB 119,102,51). Never rotate that pen with the bike.
        return y>=60&&(c&0xffffffu)==0x00336677u&&(c>>24)!=0;
    }
    static bool WheeliePass(unsigned pass){
        // Replay-friendly pseudorandom roll, independent of guest RNG.
        uint32_t x=uint32_t(pass)+0x9e3779b9u;
        x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;
        return x%100u<30u;
    }
    bool DecideWheelie(unsigned pass){
        ++wheelieAttempts_;
        // Count actual midpoint opportunities rather than planned tricks.
        // Round upward so every prefix has at least 30% successful lifts.
        const uint64_t required=(3u*wheelieAttempts_+9u)/10u;
        const bool lift=WheeliePass(pass)||wheelieSuccesses_<required;
        if(lift)++wheelieSuccesses_;
        return lift;
    }
    void DrawRider(std::vector<uint32_t>& dst,const Image& body,const Image& h,
                   int center,int top,bool right,double lift){
        const int bx=center-64,by=top+448-80;
        const int hx=center+(right?8:-8)-8,hy=top+448-64-32;
        const auto bodyAt=[&](int x,int y){
            if(x<0||x>=body.width||y<0||y>=body.height)return uint32_t(0);
            return body.pixels[size_t(y)*body.width+(right?body.width-1-x:x)];
        };
        const auto headAt=[&](int x,int y){
            if(x<0||x>=h.width||y<0||y>=h.height)return uint32_t(0);
            return h.pixels[size_t(y)*h.width+(right?h.width-1-x:x)];
        };
        // Keep the shadow in its unrotated ground plane; disappear in
        // lockstep with the lift, then stay absent until the rider exits.
        const int shadowOpacity=int(std::lround(255.0*(1.0-lift)));
        if(shadowOpacity>0)for(int y=60;y<body.height;++y){
            const int py=by+y;if(py<0||py>=H)continue;
            for(int x=0;x<body.width;++x){
                const int px=bx+x;if(px<0||px>=W)continue;
                const auto c=bodyAt(x,y);
                if(ShadowInk(c,y))StageBlend(dst[size_t(py)*W+px],c,shadowOpacity,255);
            }
        }
        // Rotate the assembled body and head around the actual rear axle
        // (91,64 in the native 128x80 left-facing body). Pixel center
        // mirroring gives axle x=36 for the right-facing body.
        const int ax=bx+(right?36:91),ay=by+64;
        constexpr double quarterTurn=0.7853981633974483;
        const double angle=(right?-1.0:1.0)*quarterTurn*lift;
        const double cs=std::cos(angle),sn=std::sin(angle);
        const int minX=std::max(0,lift>0?ax-150:bx);
        const int maxX=std::min(W,lift>0?ax+151:bx+body.width);
        const int minY=std::max(0,lift>0?ay-150:std::min(by,hy));
        const int maxY=std::min(H,lift>0?ay+151:by+body.height);
        for(int py=minY;py<maxY;++py)for(int px=minX;px<maxX;++px){
            const double dx=px-ax,dy=py-ay;
            const int sx=ax+int(std::lround(cs*dx+sn*dy));
            const int sy=ay+int(std::lround(-sn*dx+cs*dy));
            const auto c=bodyAt(sx-bx,sy-by);
            if(!ShadowInk(c,sy-by))StageBlend(dst[size_t(py)*W+px],c,255,255);
            const auto face=headAt(sx-hx,sy-hy);
            if(face>>24)StageBlend(dst[size_t(py)*W+px],face,255,255);
        }
    }
    void Riders(std::vector<uint32_t>& dst,int left,int top,unsigned t){
        // World-space route: the playable ground is native atlas x256..1023.
        // Spawn 80px beyond either end. Camera shifts are applied ONLY at
        // rendering, so fighter motion cannot alter world position or speed.
        constexpr int begin=176,end=1104;
        constexpr unsigned travel=(end-begin)/2;
        constexpr unsigned delays[]={60,300,300,420,420,420,420,300};
        constexpr unsigned cycle=2640;
        if(lastRiderTime_!=~0u&&t<lastRiderTime_){passes_={};wheelieAttempts_=wheelieSuccesses_=0;}
        lastRiderTime_=t;
        unsigned spawn=0;
        for(unsigned k=0;k<8;++k){
            spawn+=delays[k];
            if(t<spawn)continue;
            const unsigned repetition=(t-spawn)/cycle;
            const unsigned start=spawn+repetition*cycle,age=t-start;
            if(age>=travel)continue;
            const bool right=(k&1)!=0;
            const int world=right?begin+int(age)*2:end-int(age)*2;
            const int center=left+world;
            auto& state=passes_[k];
            const bool newPass=state.spawn!=start;
            if(newPass){state=RiderPass{};state.spawn=start;state.previousCenter=center;state.previousAge=age;}
            if(!state.wheelieDecided){
                // Decide once, at the actual midpoint crossing. Camera
                // jumps cannot silently discard a selected wheelie.
                const bool crossed=!newPass&&
                    ((state.previousCenter<W/2&&center>=W/2)||
                     (state.previousCenter>W/2&&center<=W/2));
                if(std::abs(center-W/2)<=3||crossed){
                    state.wheelieDecided=true;
                    if(DecideWheelie(repetition*8+k))state.liftAge=age;
                }
            }
            state.previousCenter=center;state.previousAge=age;
            const double lift=state.liftAge==~0u?0.0:
                std::clamp(double(age-state.liftAge)/60.0,0.0,1.0);
            const unsigned pal=(k+repetition)%3,pose=(age/8)%6,head=(k*3+1+repetition)%8;
            DrawRider(dst,riders_[pal][pose],heads_[pal][head],center,top,right,lift);
        }
        // Ground rocks are stationary scenery; only the ground camera
        // transform changes their screen position.
        for(unsigned k=0;k<2;++k){
            const auto& a=loose_[k];const int x=k?879:432,y=k?476:473;
            StageBlit(dst,W,H,a,{0,0,a.width,a.height},{left+x,top+y,a.width,a.height});
        }
    }
public:
    void Clear(){art_={};scratch_={};actors_.clear();riders_={};heads_={};loose_={};fog_.clear();passes_={};lastRiderTime_=~0u;wheelieAttempts_=wheelieSuccesses_=0;}
    template<class Loader> void Load(Loader load){
        Clear();
        for(unsigned n=0;n<3;++n){
            art_[n]=load(root_+"cl_scroll"+std::to_string(n+1)+".png");
            if(art_[n].width!=1024||art_[n].height!=512||!art_[n].Valid())throw std::runtime_error("Chun expects authored 1024x512 layers");
        }
        const auto add=[&](int id,int layer,int x,int y,std::initializer_list<unsigned> f,std::initializer_list<unsigned> w){
            Actor a{layer,x,y,Read(load,id,"fight",f),{},{}};
            if(w.size())a.win=Read(load,id,"round_over",w);
            Register(std::move(a),id);
        };
        add(0,2,368,352,{120,12,12,12,62,12,12,12,12,12,12,12},{10,10,10,10});
        add(1,2,480,352,{10,10,10,10,10,10,10,10,77},{8,8,8,8});
        add(2,2,592,384,{80,7,7,7,7,7,7,7,7,7,7,7},{7,7,7,7});
        add(3,2,704,352,{80,13,13,13},{10,10,10,10});
        add(4,2,832,384,{12,12},{});
        add(5,2,912,304,{8,8,8},{});
        add(6,3,628,256,{50,50},{});
        add(7,3,308,256,{50,50},{});
        for(unsigned p=0;p<3;++p){
            for(unsigned i=0;i<6;++i){
                char f[80];std::snprintf(f,sizeof(f),"actors/008/rider_%02u_pal%u.png",i,p+29);
                riders_[p][i]=load(root_+f);if(!riders_[p][i].Valid())throw std::runtime_error("Chun rider missing");
            }
            for(unsigned i=0;i<8;++i){
                char f[80];std::snprintf(f,sizeof(f),"actors/008/head_%02u_pal%u.png",i,p+29);
                heads_[p][i]=load(root_+f);if(!heads_[p][i].Valid())throw std::runtime_error("Chun rider head missing");
            }
        }
        for(unsigned i=0;i<2;++i){
            char f[80];std::snprintf(f,sizeof(f),"actors/%03u/initial.png",i+9);
            loose_[i]=load(root_+f);if(!loose_[i].Valid())throw std::runtime_error("Chun loose OBJ missing");
        }
        std::fprintf(stderr,"Shopping District: %zu/8 mixed native actor regions plus 3 OBJ controllers\n",actors_.size());
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned t,bool win,unsigned wt){
        for(int layer=3;layer>=2;--layer){
            auto& a=scratch_[size_t(layer-2)];a=art_[size_t(layer-1)];
            for(const auto& actor:actors_)if(actor.layer==layer){
                const bool victory=win&&!actor.win.images.empty();
                const auto& clip=victory?actor.win:actor.fight;
                const auto& f=clip.images[Pose(clip.ticks,victory?wt:t,victory)];
                for(int yy=0;yy<f.height;++yy)for(int xx=0;xx<f.width;++xx){
                    const size_t i=size_t(yy)*f.width+xx;
                    if(actor.mask[i])a.pixels[size_t(actor.y+yy)*a.width+actor.x+xx]=f.pixels[i];
                }
            }
            if(layer==2)Chickens(a,t);
            const int left=X(a.width,x,layer==2?100:45),top=Y(a.height,y);
            StageBlit(dst,W,H,a,{0,0,a.width,a.height},{left,top,a.width,a.height});
            if(layer==2)Riders(dst,left,top,t);
        }
        Fog(x,y,t);
    }
    void PaintFog(uint32_t* dst,size_t count,unsigned width,unsigned height,
                  const std::array<bool,H>& visible,const std::array<stagefx::Effect,H>& effects)const{
        if(!dst||width!=W||height!=H||count<size_t(W)*H||fog_.size()!=size_t(W)*H)return;
        for(unsigned y=0;y<H;++y)if(visible[y])for(unsigned x=0;x<W;++x){
            const size_t n=size_t(y)*W+x;
            StageBlend(dst[n],effects[y].Apply(fog_[n]),255,255);
        }
    }
};
}
