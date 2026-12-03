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
    struct Actor{int layer=0,x=0,y=0;Clip fight,win;std::vector<uint8_t> mask;};
    std::array<Image,7> art_,scratch_;
    std::vector<Actor> actors_;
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
    // The seven edited layers need not preserve native atlas positions.
    // Choose a distinctive opaque reference pixel, search its occurrences,
    // then score the full native patch. Never guess on an ambiguous match.
    bool Register(Actor& a,const std::string& id){
        const auto& b=art_[size_t(a.layer-1)];const auto& ref=a.fight.images.front();
        if(ref.width>b.width||ref.height>b.height)return false;
        for(const auto* clip:{&a.fight,&a.win})for(const auto& f:clip->images)
            if(f.width!=ref.width||f.height!=ref.height)throw std::runtime_error("Ken inconsistent native actor size");
        std::map<uint32_t,unsigned> freq;
        for(auto p:b.pixels)if(p>>24)++freq[p];
        struct Sample{int x,y;uint32_t c;unsigned count;};
        std::vector<Sample> samples;
        for(int y=0;y<ref.height;++y)for(int x=0;x<ref.width;++x){
            auto p=ref.pixels[size_t(y)*ref.width+x];if(!(p>>24))continue;
            auto it=freq.find(p);if(it!=freq.end())samples.push_back({x,y,p,it->second});
        }
        if(samples.empty())return false;
        std::stable_sort(samples.begin(),samples.end(),[](const Sample& x,const Sample& y){return x.count<y.count;});
        unsigned total=0;for(auto p:ref.pixels)total+=(p>>24)!=0;
        if(!total)return false;
        std::map<std::pair<int,int>,unsigned> candidates;
        // Several rare pixels allow cropped mixed-tile patches to register.
        for(size_t n=0;n<std::min<size_t>(12,samples.size());++n){
            const auto& p=samples[n];
            for(int y=p.y;y<=b.height-ref.height+p.y;++y)
                for(int x=p.x;x<=b.width-ref.width+p.x;++x)
                    if(b.pixels[size_t(y)*b.width+x]==p.c)++candidates[{x-p.x,y-p.y}];
        }
        unsigned best=0,second=0;int bx=0,by=0;
        for(const auto& entry:candidates){
            const auto [x,y]=entry.first;
            unsigned count=0;
            for(int yy=0;yy<ref.height;++yy)for(int xx=0;xx<ref.width;++xx){
                const auto p=ref.pixels[size_t(yy)*ref.width+xx];
                if((p>>24)&&p==b.pixels[size_t(y+yy)*b.width+x+xx])++count;
            }
            if(count>best){second=best;best=count;bx=x;by=y;}else second=std::max(second,count);
        }
        if(best*100u<total*65u||best==second){
            std::fprintf(stderr,"Ken actor %s layer %d not registered: %u/%u matches, second %u\n",id.c_str(),a.layer,best,total,second);
            return false;
        }
        a.x=bx;a.y=by;a.mask.resize(ref.pixels.size());
        for(int y=0;y<ref.height;++y)for(int x=0;x<ref.width;++x){
            size_t i=size_t(y)*ref.width+x;
            a.mask[i]=uint8_t(Same(ref.pixels[i],b.pixels[size_t(by+y)*b.width+bx+x]));
        }
        std::fprintf(stderr,"Ken actor %s layer %d at %d,%d: %u/%u native pixels matched\n",id.c_str(),a.layer,bx,by,best,total);
        return true;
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
    void Clear(){art_={};scratch_={};actors_.clear();foreground_.clear();minimum_=9;cloudX_=cloudWidth_=chainShift_=boatShift_=0;}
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
        const auto add=[&](const std::string& id,int layer,std::initializer_list<unsigned> fight,std::initializer_list<unsigned> win){
            Actor a;a.layer=layer;a.fight=Read(load,id,"fight",fight);a.win=Read(load,id,"round_over",win);
            if(Register(a,id))actors_.push_back(std::move(a));
        };
        add("005",5,{8,8,8},{8,8,8}); // flag rides the rear boat
        add("006",3,{10,10,40,10,10,10,10,10,120},{12,12,12,12});
        add("007",3,{15,8,6,8,60,8,6,8},{10,10,10,10});
        add("008",3,{40,8,6,8},{12,8,6,8});
        add("009",3,{13,13,13,13},{10,10,10,10});
        add("010",3,{8,8,8,8},{8,8,8,8});
        add("011",3,{8,40,8,22,8},{8,8});
        add("012",3,{38,8,18,8},{13,13});
        std::fprintf(stderr,"Ken loaded: %zu/8 native actors, camera min %d; zero bottom padding\n",actors_.size(),minimum_);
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
                        if(actor.mask[i])a.pixels[size_t(actor.y+yy)*a.width+actor.x+xx]=f.pixels[i];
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
