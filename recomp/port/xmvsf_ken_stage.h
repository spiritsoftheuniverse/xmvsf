// Ken Harbor: authored seven-layer composition, native patches and deterministic bobbing.
#pragma once
#include "xmvsf_stage_raster.h"
#include "xmvsf_home.h"
#include <filesystem>
#include <cmath>
#include <map>
#include <stdexcept>
#include <initializer_list>
#include <cctype>
#include <limits>
namespace port::xmvsf_home::ken_fx {
namespace fs=std::filesystem;
constexpr int W=384,H=224;
constexpr std::array<int,7> Rates{{118,100,100,52,52,52,15}};
inline constexpr int X(int width,int camera,int rate){
    return 384-width+(384-std::clamp(camera,0,384))*rate/100;
}
inline constexpr int Y(int height,int camera){return 480-height-std::clamp(camera,-14,256);}
inline constexpr int CameraMin(int height){return std::clamp(480-height,-14,256);}
inline int Bob(unsigned t,unsigned period){
    constexpr double tau=6.283185307179586;
    return int(std::lround(2.5*(1.0-std::cos(tau*double(t%period)/period))));
}
inline int Wrap(int x,int w){int n=x%w;return n<0?n+w:n;}
inline size_t Pose(const std::vector<unsigned>& ticks,unsigned t,bool win){
    const auto dur=[&](unsigned n){return std::max(1u,win?n/3:n);};
    unsigned cycle=0;for(auto n:ticks)cycle+=dur(n);
    if(!cycle)return 0;
    t%=cycle;for(size_t i=0;i<ticks.size();++i){auto d=dur(ticks[i]);if(t<d)return i;t-=d;}
    return 0;
}
struct Flow{double x,y;};
inline Flow Curl(double x,double y,double t,int width){
    const double k=6.283185307179586/std::max(width,1);
    const double p=x*k,q=y*k;
    const double a=11*p+15*q+t*0.009+0.6*std::sin(3*p-5*q-t*0.006);
    const double b=19*p-23*q-t*0.012,c=29*p+31*q+t*0.008;
    const double m=std::cos(3*p-5*q-t*0.006);
    return {3.4*(std::cos(a)*(15-3*m)/15.0-0.45*std::cos(b)+0.19*std::cos(c)),
            2.7*(-std::cos(a)*(11+1.8*m)/15.0-0.37*std::cos(b)-0.22*std::cos(c))};
}
inline std::string Normalize(std::string s){
    std::string out;for(unsigned char c:s)if(std::isalnum(c))out+=char(std::tolower(c));return out;
}
inline std::array<std::string,7> Resolve(){
    const auto thumb=FindAsset("stagethumbs/xmvsf2/11_ken.png");
    if(thumb.empty())throw std::runtime_error("Ken thumbnail missing");
    const fs::path art=fs::path(thumb).parent_path().parent_path().parent_path();
    const auto native=art.parent_path()/"cps1_extractor/exports/sf2hf/stages/04_Ken";
    std::array<std::string,7> result{};
    for(const auto& root:{art,native}){
        std::error_code ec;
        for(fs::recursive_directory_iterator it(root,fs::directory_options::skip_permission_denied,ec),end;!ec&&it!=end;it.increment(ec)){
            if(!it->is_regular_file(ec)||Normalize(it->path().extension().string())!="png")continue;
            const auto n=Normalize(it->path().stem().string());
            for(unsigned i=0;i<7;++i){
                const auto number=std::to_string(i+1);
                if(n!="kenstagescroll"+number&&n!="kenstage"+number&&n!="kenstage0"+number&&n!="kenstagescroll0"+number)continue;
                auto relative=it->path().lexically_relative(art).generic_string();
                if(!result[i].empty()&&result[i]!=relative)throw std::runtime_error("Ken duplicate authored scroll "+number);
                result[i]=std::move(relative);
            }
        }
    }
    for(unsigned i=0;i<7;++i)if(result[i].empty())
        throw std::runtime_error("Missing authored kenstage_scroll"+std::to_string(i+1)+".png (under _art or 04_Ken)");
    return result;
}
template<class Image> class State {
    const std::string native_="../cps1_extractor/exports/sf2hf/stages/04_Ken/actors/";
    struct Clip{std::vector<Image> images;std::vector<unsigned> ticks;};
    struct Actor{std::string id;int layer=0,nx=0,ny=0,x=0,y=0;Clip fight,win;std::vector<uint8_t> mask;std::map<uint32_t,uint32_t> palette;};
    std::array<Image,7> art_,scratch_;
    std::vector<Actor> actors_;
    Clip boatEffect_;
    int boatDX_=0,boatDY_=0;
    int minimum_=9;
    int cloudX_=0,cloudWidth_=0;
    int chainShift_=0,boatShift_=0;
    std::vector<uint32_t> foreground_;
    template<class Loader> Clip Read(Loader& load,const std::string& id,const char* state,std::initializer_list<unsigned> ticks){
        Clip c;c.ticks.assign(ticks);
        for(size_t n=0;n<c.ticks.size();++n){
            char file[80];std::snprintf(file,sizeof(file),"%s/native_%s_%03zu.png",id.c_str(),state,n);
            auto a=load(native_+file);
            if(!a.Valid())throw std::runtime_error("Ken native actor image invalid");
            c.images.push_back(std::move(a));
        }
        return c;
    }
    static bool Same(uint32_t a,uint32_t b){return a==b||(!(a>>24)&&!(b>>24));}
    struct Bounds{int x0,y0,x1,y1;};
    static Bounds Visible(const Image& a){
        Bounds b{a.width,a.height,-1,-1};
        for(int y=0;y<a.height;++y)for(int x=0;x<a.width;++x)
            if(a.pixels[size_t(y)*a.width+x]>>24){
                b.x0=std::min(b.x0,x);b.y0=std::min(b.y0,y);
                b.x1=std::max(b.x1,x);b.y1=std::max(b.y1,y);
            }
        return b;
    }
    static unsigned Distance(uint32_t a,uint32_t b){
        if(!(a>>24)&&!(b>>24))return 0;
        if(!(a>>24)||!(b>>24))return 765;
        unsigned sum=0;for(unsigned k=0;k<24;k+=8)
            sum+=unsigned(std::abs(int((a>>k)&255)-int((b>>k)&255)));
        return sum;
    }
    // Align the whole native boat, not each mixed-background tile separately.
    // The unedited hull and its native actor positions share one translation.
    // Start at its alpha-bounds bottom/left anchor, then refine using original
    // scenery (not frame zero, which may be a different idle pose).
    void AlignBoat(const Image& native){
        const auto& a=art_[2];const auto b=Visible(a),n=Visible(native);
        const int dx0=b.x0-n.x0,dy0=b.y1-n.y1;
        struct Sample{int x,y;uint32_t color;};
        std::vector<Sample> sample;
        for(int y=n.y0;y<=n.y1;y+=3)for(int x=n.x0;x<=n.x1;x+=3){
            auto c=native.pixels[size_t(y)*native.width+x];
            if(!(c>>24))continue;
            // Prefer corners/texture rather than flat hull paint.
            if(x+1<native.width&&Distance(c,native.pixels[size_t(y)*native.width+x+1])>20)
                sample.push_back({x,y,c});
        }
        int best=std::numeric_limits<int>::min();
        boatDX_=dx0;boatDY_=dy0;
        for(int dy=dy0-24;dy<=dy0+24;++dy)for(int dx=dx0-24;dx<=dx0+24;++dx){
            int score=0;
            for(const auto& p:sample){
                int x=p.x+dx,y=p.y+dy;
                if(x<0||x>=a.width||y<0||y>=a.height)continue;
                unsigned q=Distance(p.color,a.pixels[size_t(y)*a.width+x]);
                score+=q==0?6:q<=36?3:q<=75?1:0;
            }
            score-=std::abs(dx-dx0)+std::abs(dy-dy0);
            if(score>best){best=score;boatDX_=dx;boatDY_=dy;}
        }
        std::fprintf(stderr,"Ken native boat registration: dx=%d dy=%d score=%d (%zu samples)\n",boatDX_,boatDY_,best,sample.size());
    }
    // Locate the flag separately since it was moved onto authored scroll5.
    // Search exact opaque reference pixels across all of its native poses.
    bool AlignFlag(Actor& a){
        const auto& b=art_[4];const auto& ref=a.fight.images.front();
        if(ref.width>b.width||ref.height>b.height)return false;
        unsigned best=0;int bx=0,by=0;
        for(const auto& f:a.fight.images){
            std::map<uint32_t,unsigned> freq;
            for(auto c:b.pixels)if(c>>24)++freq[c];
            int rx=-1,ry=0;unsigned rare=~0u;
            for(int y=0;y<f.height;++y)for(int x=0;x<f.width;++x){
                auto c=f.pixels[size_t(y)*f.width+x];auto it=freq.find(c);
                if((c>>24)&&it!=freq.end()&&it->second<rare){rx=x;ry=y;rare=it->second;}
            }
            if(rx<0)continue;
            auto key=f.pixels[size_t(ry)*f.width+rx];
            for(int y=0;y<=b.height-f.height;++y)for(int x=0;x<=b.width-f.width;++x){
                if(b.pixels[size_t(y+ry)*b.width+x+rx]!=key)continue;
                unsigned hit=0;
                for(int yy=0;yy<f.height;++yy)for(int xx=0;xx<f.width;++xx){
                    auto c=f.pixels[size_t(yy)*f.width+xx];
                    if((c>>24)&&c==b.pixels[size_t(y+yy)*b.width+x+xx])++hit;
                }
                if(hit>best){best=hit;bx=x;by=y;}
            }
        }
        if(best<8)return false;
        a.x=bx;a.y=by;return true;
    }
    bool Register(Actor& a){
        const auto& b=art_[size_t(a.layer-1)];const auto& ref=a.fight.images.front();
        for(const auto* clip:{&a.fight,&a.win})for(const auto& f:clip->images)
            if(f.width!=ref.width||f.height!=ref.height)throw std::runtime_error("Ken inconsistent native actor size");
        if(a.layer==3){a.x=a.nx+boatDX_;a.y=a.ny+boatDY_;}
        else if(!AlignFlag(a)){std::fprintf(stderr,"Ken flag registration failed\n");return false;}
        a.mask.assign(ref.pixels.size(),0);
        // Only pixels which actually change during a native animation are
        // owned by that actor. Overlapping mixed-tile regions therefore
        // cannot paint a neighbor's static pose over its animation.
        // Derive an optional palette translation from unchanged scenery.
        std::map<uint32_t,std::map<uint32_t,unsigned>> colors;
        for(int y=0;y<ref.height;++y)for(int x=0;x<ref.width;++x){
            const int bx=a.x+x,by=a.y+y;
            if(bx<0||bx>=b.width||by<0||by>=b.height)continue;
            size_t k=size_t(y)*ref.width+x;
            auto c=ref.pixels[k],local=b.pixels[size_t(by)*b.width+bx];
            bool changes=false;
            for(const auto* clip:{&a.fight,&a.win})for(const auto& f:clip->images)
                changes|=!Same(c,f.pixels[k]);
            if(!changes&&(c>>24)&&(local>>24)&&Distance(c,local)<=120)
                ++colors[c][local];
        }
        for(const auto& [color,choices]:colors){
            unsigned count=0;uint32_t value=color;
            for(const auto& [local,n]:choices)if(n>count){count=n;value=local;}
            if(count>=3)a.palette[color]=value;
        }
        unsigned owned=0;
        for(int y=0;y<ref.height;++y)for(int x=0;x<ref.width;++x){
            const int bx=a.x+x,by=a.y+y;
            if(bx<0||bx>=b.width||by<0||by>=b.height)continue;
            const size_t k=size_t(y)*ref.width+x;
            const auto c=ref.pixels[k],local=b.pixels[size_t(by)*b.width+bx];
            bool changes=false;
            for(const auto* clip:{&a.fight,&a.win})for(const auto& f:clip->images)
                changes|=!Same(c,f.pixels[k]);
            if(!changes)continue;
            // Preserve cut-out regions. When the authored boat is opaque
            // at an animated pixel, use the native clip even if its idle
            // pose or palette was edited. Do not restore clipped scenery.
            if(!(local>>24)&&c>>24)continue;
            a.mask[k]=1;++owned;
        }
        std::fprintf(stderr,"Ken actor %s layer %d at %d,%d: %u changing pixels\n",a.id.c_str(),a.layer,a.x,a.y,owned);
        return owned!=0;
    }
    static unsigned Lum(uint32_t c){return ((c&255)*3+((c>>8)&255)*6+((c>>16)&255))/10;}
    static bool WaterInk(uint32_t c){
        const int r=int(c&255),g=int((c>>8)&255),b=int((c>>16)&255);
        return (c>>24)!=0&&b>=r+12&&b>=g+8;
    }
    // Inverse nearest-neighbor wave sampling inside blue-purple water
    // only. Geometry/alpha outside the water mask stays exactly authored.
    // Use the common right-anchored world coordinates for phase so both
    // water pieces move as one surface, even when their canvas widths differ.
    void Ripple(std::vector<uint32_t>& dst,const Image& a,int left,int top,unsigned t)const{
        const double time=double(t%1800u)*6.283185307179586/1800.0;
        const int x0=std::max(0,left),x1=std::min(W,left+a.width);
        const int y0=std::max(0,top),y1=std::min(H,top+a.height);
        for(int py=y0;py<y1;++py){
            const int sy=py-top,wy=sy-a.height;
            const double row=wy*0.29;
            const int dx=int(std::lround(1.6*std::sin(row-time*14.0)+0.8*std::sin(row*0.57+time*9.0)));
            for(int px=x0;px<x1;++px){
                const int sx=px-left,wx=sx-a.width;
                const auto original=a.pixels[size_t(sy)*a.width+sx];
                if(!(original>>24))continue;
                uint32_t color=original;
                if(WaterInk(original)){
                    const int dy=int(std::lround(1.25*std::sin(wx*0.071+row*0.65-time*11.0)));
                    const int xx=std::clamp(sx+dx,0,a.width-1),yy=std::clamp(sy+dy,0,a.height-1);
                    const auto sample=a.pixels[size_t(yy)*a.width+xx];
                    if(WaterInk(sample))color=(sample&0xffffffu)|(original&0xff000000u);
                }
                StageBlend(dst[size_t(py)*W+px],color,255,255);
            }
        }
    }
    void Sky(std::vector<uint32_t>& dst,int cameraX,int cameraY,unsigned t)const{
        const auto& a=art_[6];const int top=Y(a.height,cameraY);
        const int left=X(a.width,cameraX,Rates[6])+cloudX_;
        const int period=cloudWidth_;
        if(period<=0)return;
        const double drift=std::fmod(double(t)*0.14,double(period));
        constexpr int cell=8,nx=W/cell+1,ny=H/cell+1;
        std::array<Flow,nx*ny> flow{};
        for(int j=0;j<ny;++j)for(int i=0;i<nx;++i)
            flow[size_t(j)*nx+i]=Curl(i*cell-left-drift,j*cell-top,t,period);
        const auto at=[&](int x,int y){return a.pixels[size_t(std::clamp(y,0,a.height-1))*a.width+cloudX_+Wrap(x,period)];};
        for(int py=0;py<H;++py)for(int px=0;px<W;++px){
            const double x=px-left-drift;const int y=py-top;
            if(y<0||y>=a.height)continue;
            const auto p=at(int(std::lround(x)),y);
            // Treat local darker cloud edges more strongly than the
            // interiors; the island forms belong to separate solid layers.
            const int sx=int(std::lround(x));
            const unsigned nearby=std::max({Lum(at(sx-3,y)),Lum(at(sx+3,y)),Lum(at(sx,y-3)),Lum(at(sx,y+3))});
            const double edge=std::clamp((double(nearby)-Lum(p))/45.0,0.0,1.0);
            const int i=px/cell,j=py/cell;const double fx=double(px%cell)/cell,fy=double(py%cell)/cell;
            const auto& f00=flow[size_t(j)*nx+i];const auto& f10=flow[size_t(j)*nx+i+1];
            const auto& f01=flow[size_t(j+1)*nx+i];const auto& f11=flow[size_t(j+1)*nx+i+1];
            const auto interp=[&](double a,double b,double c,double d){return (a+(b-a)*fx)*(1-fy)+(c+(d-c)*fx)*fy;};
            const double amount=0.45+0.9*edge;
            const int xx=int(std::lround(x+amount*interp(f00.x,f10.x,f01.x,f11.x)));
            const int yy=int(std::lround(y+amount*interp(f00.y,f10.y,f01.y,f11.y)));
            StageBlend(dst[size_t(py)*W+px],at(xx,yy),255,255);
        }
    }
public:
    void Clear(){art_={};scratch_={};actors_.clear();boatEffect_={};boatDX_=boatDY_=0;foreground_.clear();minimum_=9;cloudX_=cloudWidth_=chainShift_=boatShift_=0;}
    int MinCamera()const{return minimum_;}
    const uint32_t* ForegroundLine(int line)const{
        return line>=0&&line<H&&foreground_.size()==size_t(W)*H?foreground_.data()+size_t(line)*W:nullptr;
    }
    template<class Loader> void Load(Loader load){
        Clear();
        auto paths=Resolve();
        int maxHeight=0;
        for(unsigned n=0;n<7;++n){
            art_[n]=load(paths[n]);
            if(!art_[n].Valid())throw std::runtime_error("Invalid Ken authored scroll");
            maxHeight=std::max(maxHeight,art_[n].height);
        }
        // The native left boat is a cut-off continuation of the harbor.
        // Put its authored cut edge just beyond the left camera limit.
        // Its entire parent layer (including native actors) moves together.
        const auto& boat=art_[2];
        int boatFirst=boat.width;
        for(int yy=0;yy<boat.height;++yy)for(int xx=0;xx<boatFirst;++xx)
            if(boat.pixels[size_t(yy)*boat.width+xx]>>24)boatFirst=xx;
        if(boatFirst<boat.width)
            boatShift_=std::max(0,X(boat.width,0,Rates[2])+boatFirst+2);
        std::fprintf(stderr,"Ken left boat X shift %dpx; source edge %d\n",boatShift_,boatFirst);
        // Shift by half the visible chain artwork width, not half the
        // padded stage canvas. Preserve scale and foreground camera rate.
        const auto& chain=art_[0];
        int chainFirst=chain.width,chainLast=-1;
        for(int yy=0;yy<chain.height;++yy)for(int xx=0;xx<chain.width;++xx)
            if(chain.pixels[size_t(yy)*chain.width+xx]>>24){
                chainFirst=std::min(chainFirst,xx);chainLast=std::max(chainLast,xx);
            }
        chainShift_=chainLast>=chainFirst?(chainLast-chainFirst+1)/2:0;
        std::fprintf(stderr,"Ken chains shifted left %dpx (half visible width)\n",chainShift_);
        // Remove only fully transparent outer X columns from the repeat
        // period. Keep vertical registration and internal alpha unchanged.
        const auto& sky=art_[6];
        int first=sky.width,last=-1;
        for(int yy=0;yy<sky.height;++yy)for(int xx=0;xx<sky.width;++xx)
            if(sky.pixels[size_t(yy)*sky.width+xx]>>24){first=std::min(first,xx);last=std::max(last,xx);}
        if(last<first)throw std::runtime_error("Ken cloud layer is fully transparent");
        cloudX_=first;cloudWidth_=last-first+1;
        std::fprintf(stderr,"Ken cloud X wrap: source %d..%d, period %dpx\n",first,last,cloudWidth_);
        if(art_[1].width<768)throw std::runtime_error("Ken fighter ground does not cover world");
        // No bottom padding. The tallest authored canvas defines the
        // ceiling, and the foreground is not allowed beyond that ceiling.
        minimum_=CameraMin(maxHeight);
        const auto nativeBoat=load("../cps1_extractor/exports/sf2hf/stages/04_Ken/scroll3.png");
        if(!nativeBoat.Valid())throw std::runtime_error("Ken native boat reference missing");
        AlignBoat(nativeBoat);
        const auto add=[&](const std::string& id,int layer,int nx,int ny,std::initializer_list<unsigned> fight,std::initializer_list<unsigned> win){
            Actor a;a.id=id;a.layer=layer;a.nx=nx;a.ny=ny;a.fight=Read(load,id,"fight",fight);a.win=Read(load,id,"round_over",win);
            if(Register(a))actors_.push_back(std::move(a));
        };
        add("005",5,816,272,{8,8,8},{8,8,8}); // flag rides the rear boat
        add("006",3,448,256,{10,10,40,10,10,10,10,10,120},{12,12,12,12});
        add("007",3,608,352,{15,8,6,8,60,8,6,8},{10,10,10,10});
        add("008",3,448,352,{40,8,6,8},{12,8,6,8});
        add("009",3,512,352,{13,13,13,13},{10,10,10,10});
        add("010",3,416,288,{8,8,8,8},{8,8,8,8});
        add("011",3,544,384,{8,40,8,22,8},{8,8});
        add("012",3,480,352,{38,8,18,8},{13,13});
        // Ninth native actor: transparent waterline OBJ tied to scroll3.
        boatEffect_.ticks={16,10,12,14,16,14,12,10};
        for(unsigned n=0;n<8;++n){
            char file[48];std::snprintf(file,sizeof(file),"013/boat_%03u.png",n);
            auto img=load(native_+file);
            if(!img.Valid())throw std::runtime_error("Ken native boat effect missing");
            boatEffect_.images.push_back(std::move(img));
        }
        std::fprintf(stderr,"Ken loaded: %zu/9 native animations (including boat effect 013), camera min %d; zero bottom padding\n",actors_.size()+1,minimum_);
    }
    void Paint(std::vector<uint32_t>& dst,int x,int y,unsigned t,bool win,unsigned wt){
        Sky(dst,x,y,t);
        for(int layer=6;layer>=2;--layer){
            const auto& base=art_[size_t(layer-1)];
            const Image* source=&base;
            if(layer==3||layer==5){
                auto& a=scratch_[size_t(layer-1)];a=base;
                for(const auto& actor:actors_)if(actor.layer==layer){
                    const auto& clip=win?actor.win:actor.fight;
                    const auto& f=clip.images[Pose(clip.ticks,win?wt:t,win)];
                    for(int yy=0;yy<f.height;++yy)for(int xx=0;xx<f.width;++xx){
                        const size_t i=size_t(yy)*f.width+xx;
                        if(!actor.mask[i])continue;
                        const auto c=f.pixels[i];const auto it=actor.palette.find(c);
                        a.pixels[size_t(actor.y+yy)*a.width+actor.x+xx]=it==actor.palette.end()?c:it->second;
                    }
                }
                source=&a;
            }
            const auto& a=*source;
            const int bob=layer==3?Bob(t,240):layer==5?Bob(t,330):0;
            const int left=X(a.width,x,Rates[size_t(layer-1)])-(layer==3?boatShift_:0);
            const int top=Y(a.height,y)+bob;
            if(layer==4||layer==6)Ripple(dst,a,left,top,t);
            else StageBlit(dst,W,H,a,{0,0,a.width,a.height},{left,top,a.width,a.height});
            if(layer==3&&!boatEffect_.images.empty()){
                const auto n=Pose(boatEffect_.ticks,t,false);
                const auto& f=boatEffect_.images[n];
                const int fx=left+boatDX_+(n==0?576:320),fy=top+boatDY_+432;
                StageBlit(dst,W,H,f,{0,0,f.width,f.height},{fx,fy,f.width,f.height});
            }
        }
        // Scroll1 is the chains: retain source alpha for the post-OBJ
        // compositor. StageBlit onto a transparent surface would flatten it.
        foreground_.assign(size_t(W)*H,0u);
        const auto& chains=art_[0];
        const int left=X(chains.width,x,Rates[0])-chainShift_,top=Y(chains.height,y);
        for(int py=std::max(0,top);py<std::min(H,top+chains.height);++py)
            for(int px=std::max(0,left);px<std::min(W,left+chains.width);++px)
                foreground_[size_t(py)*W+px]=chains.pixels[size_t(py-top)*chains.width+px-left];
    }
};
}
