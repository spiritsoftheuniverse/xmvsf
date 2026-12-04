// Meson de la Taberna: two authored planes, native spectator poses,
// and local warm-light attenuation. No cage, no bottom offset.
#pragma once
#include "xmvsf_stage_raster.h"
#include <cmath>
#include <cstdio>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <utility>

namespace port::xmvsf_home::vega_stage {
constexpr int W=384,H=224,AW=1024,AH=512;
constexpr int X(int camera){return -256-std::clamp(camera,0,384);}
constexpr int Y(int camera){return H-AH+256-std::clamp(camera,-14,256);}
static_assert(X(0)==-256&&X(384)==-640&&Y(256)+AH==H);
inline bool Same(uint32_t a,uint32_t b){return a==b||(!(a>>24)&&!(b>>24));}
inline unsigned R(uint32_t c){return c&255u;}
inline unsigned G(uint32_t c){return (c>>8)&255u;}
inline unsigned B(uint32_t c){return (c>>16)&255u;}
inline uint32_t RGB(unsigned r,unsigned g,unsigned b){return 0xff000000u|r|(g<<8)|(b<<16);}
inline uint32_t Mix(uint32_t a,uint32_t b,unsigned p){
    const auto blend=[p](unsigned x,unsigned y){return (x*(256u-p)+y*p+128u)/256u;};
    return (a&0xff000000u)|blend(R(a),R(b))|(blend(G(a),G(b))<<8)|(blend(B(a),B(b))<<16);
}
template<class Image> class State {
    const std::string root_="../cps1_extractor/exports/sf2hf/stages/11_Vega/";
    struct Pixel{size_t at;uint32_t value;};
    struct Frame{unsigned ticks;std::vector<Pixel> pixels;};
    struct Actor{unsigned layer;std::vector<Frame> fight,win;};
    struct Light{size_t at;uint32_t dim;unsigned group;};
    std::array<Image,2> art_{},work_{};
    std::vector<Actor> actors_;
    std::vector<Light> lights_;
    // The authored crowd and ground retain their native x positions and
    // shift the source scenery down by 16 pixels. Compare against the
    // original atlas before applying any mixed-patch pixel replacement.
    template<class Loader> std::vector<Frame> Read(Loader& load,const Image& original,
        unsigned layer,int id,int x,int y,int w,int h,const char* state,std::initializer_list<unsigned> ticks){
        std::vector<Frame> out;unsigned n=0;
        for(unsigned duration:ticks){
            char file[96];std::snprintf(file,sizeof(file),"actors/%03d/raw_%s_%03u.png",id,state,n++);
            const auto src=load(root_+file);
            if(!src.Valid()||src.width!=w||src.height!=h||x<0||y<0||x+w>AW||y+h+16>AH){
                std::fprintf(stderr,"Vega actor %d invalid patch %s; retaining authored art\n",id,file);
                return {};
            }
            Frame frame{duration,{}};
            for(int yy=0;yy<h;++yy)for(int xx=0;xx<w;++xx){
                const size_t base=size_t(y+yy)*AW+x+xx,at=base+16u*AW;
                const auto before=original.pixels[base],after=src.pixels[size_t(yy)*w+xx];
                if(Same(before,after)||!Same(before,art_[layer].pixels[at]))continue;
                // Never paste the mixed tile cell's neutral backing. A
                // transparent crowd pixel reveals the authored ground.
                // In ground patches, do not erase the new masonry.
                if(layer==1&&(!(after>>24)||!(before>>24)))continue;
                if(layer==0&&(after>>24)&&R(after)==51&&G(after)==51&&B(after)==51)continue;
                frame.pixels.push_back({at,after});
            }
            out.push_back(std::move(frame));
        }
        return out;
    }
    static const Frame& Pose(const std::vector<Frame>& frames,unsigned t){
        unsigned total=0;for(const auto& f:frames)total+=f.ticks;
        t%=std::max(1u,total);
        for(const auto& f:frames){if(t<f.ticks)return f;t-=f.ticks;}
        return frames.front();
    }
    // Restrict the effect to the authored warm illumination pools:
    // upper gallery lamps, the four wall sconces, and the step lights.
    // Do not grade the tavern title, mural, patrons or green floor.
    struct Pool{int x,y,rx,ry;};
    static constexpr Pool pools_[]={
        {302,132,67,102},{428,168,47,83},{851,168,47,83},{978,132,67,102},
        {316,298,90,83},{443,329,47,45},{837,329,47,45},{964,298,90,83},
        {640,435,255,24}
    };
    static bool Warm(uint32_t c){
        const int r=int(R(c)),g=int(G(c)),b=int(B(c));
        return (c>>24)&&r>=65&&r+10>=g&&g>=28&&r-b>=24&&g-b>=-12;
    }
    void BuildLights(){
        const auto& a=art_[1];
        for(int y=0;y<AH;++y)for(int x=256;x<AW;++x){
            const size_t k=size_t(y)*AW+x;const auto c=a.pixels[k];
            if(!(c>>24))continue;
            int group=-1;double best=2.0;
            for(unsigned i=0;i<sizeof(pools_)/sizeof(pools_[0]);++i){
                const auto p=pools_[i];const double dx=double(x-p.x)/p.rx,dy=double(y-p.y)/p.ry,d=dx*dx+dy*dy;
                if(d<=1.0&&d<best){best=d;group=int(i);}
            }
            if(group<0)continue;
            const unsigned r=R(c),g=G(c),b=B(c);
            // White-hot pixels are selected only beside warm ink. Keep
            // a brighter center, while edge pixels turn golden yellow.
            unsigned nearby=0;
            if(r>=190&&g>=180&&b>=145){
                for(int yy=std::max(0,y-2);yy<=std::min(AH-1,y+2);++yy)
                    for(int xx=std::max(0,x-2);xx<=std::min(AW-1,x+2);++xx)
                        nearby+=Warm(a.pixels[size_t(yy)*AW+xx])?1u:0u;
            }
            if(!Warm(c)&&!nearby)continue;
            uint32_t target;
            if(r>=190&&g>=170&&b>=135){
                target=RGB(std::min(255u,r),std::min(g,205u),std::min(b,nearby>=5?56u:115u));
            }else{
                // Approximate the unlit masonry by removing amber from
                // the existing texture, retaining its pixel contrast.
                // The step bricks are violet rather than blue.
                const unsigned lum=(r*3u+g*5u+b*2u)/10u;
                if(group==8)target=RGB(27u+lum/4u,12u+lum/7u,70u+lum/3u);
                else target=RGB(6u+lum/9u,29u+lum/5u,51u+lum/4u);
                // Bright yellow lamp glass must stay yellow, not blue.
                if(r>=210&&g>=135&&b<135)target=RGB(r*85u/100u,g*76u/100u,b*55u/100u);
            }
            lights_.push_back({k,target,unsigned(group)});
        }
        std::fprintf(stderr,"Vega: %zu warm illumination pixels registered\n",lights_.size());
    }
    void Animate(unsigned t,bool win,unsigned wt){
        work_[0].pixels=art_[0].pixels;work_[1].pixels=art_[1].pixels;
        for(const auto& a:actors_){
            const auto& clip=win&&!a.win.empty()?a.win:a.fight;
            if(clip.empty())continue;
            const auto& f=Pose(clip,win?wt:t);
            for(const auto& p:f.pixels)work_[a.layer].pixels[p.at]=p.value;
        }
        std::array<unsigned,9> dim{};
        // Slow, independent, gentle lamp pulses. The original authored
        // color is the bright endpoint; never brighten past that artwork.
        constexpr double tau=6.283185307179586;
        for(unsigned i=0;i<dim.size();++i){
            const unsigned period=186u+17u*(i%5u);
            const double phase=0.5-0.5*std::cos(tau*double((t+i*29u)%period)/period);
            dim[i]=unsigned(std::lround(phase*13.0))*16u;
        }
        for(const auto& p:lights_){
            auto& c=work_[1].pixels[p.at];
            if(c==art_[1].pixels[p.at])c=Mix(c,p.dim,dim[p.group]);
        }
    }
public:
    void Clear(){art_={};work_={};actors_.clear();lights_.clear();}
    template<class Loader> void Load(Loader load){
        Clear();
        for(unsigned n=0;n<2;++n){
            char file[96];std::snprintf(file,sizeof(file),"vegastage_%04u_scroll%u.png",n,n+1);
            art_[n]=load(root_+file);
            if(!art_[n].Valid()||art_[n].width!=AW||art_[n].height!=AH)
                throw std::runtime_error("Vega expects authored 1024x512 PNG: "+std::string(file));
        }
        work_=art_;
        const std::array<Image,2> original={load(root_+"scroll3.png"),load(root_+"scroll2.png")};
        const auto add=[&](unsigned layer,int id,int x,int y,int w,int h,
                            std::initializer_list<unsigned> fight,std::initializer_list<unsigned> win){
            if(!original[layer].Valid()||original[layer].width!=AW||original[layer].height!=AH)return;
            Actor a{layer,Read(load,original[layer],layer,id,x,y,w,h,"fight",fight),
                          Read(load,original[layer],layer,id,x,y,w,h,"round_over",win)};
            size_t n=0;for(const auto& f:a.fight)n+=f.pixels.size();for(const auto& f:a.win)n+=f.pixels.size();
            std::fprintf(stderr,"Vega actor %d: %zu registered changing pixels across frames\n",id,n);
            if(!a.fight.empty())actors_.push_back(std::move(a));
        };
        for(int id=3;id<=6;++id){
            constexpr int x[]={320,512,896,928};
            add(0,id,x[id-3],320,32,96,{14,16,15,16,15,16,14},{8,8});
        }
        for(int id=7;id<=8;++id)add(0,id,id==7?384:768,320,32,96,{16,16,16,16,16,16,16,16},{8,8});
        for(int id=9;id<=10;++id)add(0,id,id==9?416:800,320,96,96,{16,16,16,16},{8,8,16,16,16,16});
        for(int id=11;id<=12;++id)add(0,id,id==11?544:672,352,64,32,{26,18,12,10,11,24,45,10,10,8,15,27,13,14},{11,11});
        add(0,13,608,288,32,128,{16,16,16,16,16,16,16,16},{32,8,8,16});
        add(0,14,640,288,32,128,{16,16,16,16,16,16,16,16},{8,8,48});
        add(1,15,336,336,192,64,{12,12},{8,8});
        add(1,16,752,336,192,64,{12,12},{8,8});
        BuildLights();
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned t,bool win,unsigned wt){
        Animate(t,win,wt);
        const int left=X(x),top=Y(y);
        StageBlit(dst,W,H,work_[1],{0,0,AW,AH},{left,top,AW,AH});
        StageBlit(dst,W,H,work_[0],{0,0,AW,AH},{left,top,AW,AH});
    }
};
}
