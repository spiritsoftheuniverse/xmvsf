// XMVSF II custom stages: original FBNeo artwork, native donor camera,
// CPU background at CPS2 pixel resolution. No changes to the collision map.
#pragma once
#include "xmvsf_home.h"
#include "xmvsf_fd_video.h"
#include "xmvsf_stage_raster.h"
#include "xmvsf_stage_flash.h"
#include "xmvsf_honda_assets.h"
#include "xmvsf_honda_fx.h"
#include "xmvsf_blanka_stage.h"
#include "xmvsf_ken_stage.h"
#include "xmvsf_chunli_stage.h"
#include "xmvsf_zangief_stage.h"
#include "xmvsf_dhalsim_stage.h"
#include "xmvsf_bison_stage.h"
#include "xmvsf_sagat_stage.h"
#include "xmvsf_balrog_stage.h"
#include "xmvsf_vega_stage.h"
#include "xmvsf_boomer_sprites.h"
#include <memory>
#include <chrono>
#include <cstdlib>
#include <array>
#include <cmath>
#include <map>
#include <sstream>
#include <stdexcept>
#include <limits>

namespace port::xmvsf_home {
class CustomStage {
    static constexpr int W=384,H=224,WorldW=768,WorldH=471;
    stagefx::Flash flash_;
    std::array<bool,H> stageVisible_{};
    std::array<stagefx::Effect,H> stageEffects_{};
    std::array<uint32_t,W> flashedBackground_{},flashedForeground_{};
    const uint32_t* ApplyFlash(const uint32_t* source,int line,std::array<uint32_t,W>& buffer){
        if(!source||stageEffects_[line].Identity())return source;
        for(int x=0;x<W;++x)buffer[x]=stageEffects_[line].Apply(source[x]);
        return buffer.data();
    }
    struct Layer { Image image; std::string role,group; int x=0,y=0; };
    struct Cell { int x=0,y=0,w=16,h=16,state=-1; };
    struct FactoryCell { Cell cell; std::array<int,28> states; };
    std::vector<FactoryCell> factoryCells_;
    struct Atlas { Image base,sheet; int x=0,y=0,columns=1; std::vector<Cell> cells; };
    struct WilyLayer { double xs=1,ys=1,xoff=0,yoff=0; std::array<Atlas,3> atlas; };
    std::vector<Layer> layers_;
    std::map<std::string,std::vector<size_t>> guileActors_;
    std::array<WilyLayer,3> wily_{};
    Layer skyFill_,natural_;
    struct PoseSheet { Image image; int x=0,y=0,w=0,h=0; std::vector<int> cycle; };
    PoseSheet chimney_,vapor_;
    std::map<std::pair<int,int>,std::vector<int>> factoryCycle_;
    std::vector<Layer> wilyActors_,sigmaFrames_;
    Image sigmaHot_;
    bool hondaAlign_=false;
    size_t hondaSelected_=0;
    int hondaBottomPad_=0,hondaFirstArtRow_=0,hondaCameraMin_=-14;
    std::map<std::string,std::pair<int,int>> hondaOffsets_;
    std::array<Image,4> hondaWater_{};
    std::array<Image,3> hondaFace_{};
    struct HondaSun {int x,y;uint32_t color;};
    std::vector<HondaSun> hondaSun_;
    bool hondaTraining_=false;
    honda_fx::Clock hondaClock_;
    blanka_fx::State<Image> blanka_;
    ken_fx::State<Image> ken_;
    chun_fx::State<Image> chun_;
    zangief_stage::State<Image> zangief_;
    dhalsim_stage::State<Image> dhalsim_;
    bison_stage::State<Image> bison_;
    sagat_stage::State<Image> sagat_;
    balrog_stage::State<Image> balrog_;
    vega_stage::State<Image> vega_;
    struct Reaper {
        enum Motion{Idle,Smash,Slash,Ball,Hold};
        Motion motion=Idle;unsigned modeFrame=0,hoverFrame=0,decision=0,slashes=0,last=~0u,rng=1;
        double x=384.0;int facing=-1;
        unsigned Range(unsigned a,unsigned b){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return a+rng%(b-a+1);}
        void Reset(unsigned now){
            *this=Reaper{};last=now;rng=0xa3b1c2d5u;
            x=384.0+int(Range(0,160))-80;decision=Range(240,420);
        }
        void IdleAgain(){motion=Idle;modeFrame=0;decision=Range(240,420);}
        void Choose(){
            if(slashes>=2||(slashes==1&&Range(0,99)<18)){motion=Ball;modeFrame=slashes=0;return;}
            if(Range(0,99)<15){facing=-facing;decision=Range(240,420);return;}
            facing=(628-x>=x-140)?1:-1;motion=Smash;modeFrame=0;++slashes;
        }
        void Step(){
            ++hoverFrame;++modeFrame;
            switch(motion){
            case Idle:
                x+=facing*0.55;
                if(x<=140||x>=628){x=std::clamp(x,140.0,628.0);facing=x<=140?1:-1;decision=Range(240,420);}
                if(decision)--decision;if(!decision)Choose();break;
            case Smash:if(modeFrame>=24){motion=Slash;modeFrame=0;}break;
            case Slash:
                x+=facing*3.8;
                if(x<=140||x>=628){x=std::clamp(x,140.0,628.0);facing=-facing;IdleAgain();}break;
            case Ball:if(modeFrame>=56){motion=Hold;modeFrame=0;}break;
            case Hold:if(modeFrame>=12)IdleAgain();break;
            }
        }
        void Update(unsigned elapsed){
            if(last==~0u||elapsed<last)Reset(0);
            const unsigned count=std::min(600u,elapsed-last);
            for(unsigned n=0;n<count;++n)Step();
            last=elapsed;
        }
    } reaper_;
    int boomerOffset_=0,boomerSpread_=0;
    // World registration is independent of the authored texture density.
    // Widen the trapezoid, not just its visible front lip.
    static constexpr int kBoomerFloorW=928,kBoomerFloorH=120;
    // Register the rear deck edge 52 native pixels above the grounded viewport bottom.
    static constexpr int kBoomerFloorRearRise=52;
    static constexpr int kBoomerWallW=768,kBoomerWallH=714;
    StageRect boomerFloorCrop_{};
    static StageRect BoomerFloorCrop(const Image& a){
        // The authored floor contains transparent canvas padding; fit only
        // the artwork, as with the original registered 768x89 floor.
        // Ignore isolated alpha specks in the large transparent canvas.
        int l=a.width,t=a.height,r=-1,b=-1;
        for(int y=0;y<a.height;++y){
            int solid=0;
            for(int x=0;x<a.width;++x)
                if((a.pixels[size_t(y)*a.width+x]>>24)>=128)++solid;
            if(solid>=std::max(1,a.width/20)){t=std::min(t,y);b=y;}
        }
        for(int x=0;x<a.width;++x){
            int solid=0;
            for(int y=t;y<=b;++y)
                if((a.pixels[size_t(y)*a.width+x]>>24)>=128)++solid;
            if(solid>=std::max(1,(b-t+1)/50)){l=std::min(l,x);r=x;}
        }
        return r<l||b<t?StageRect{0,0,a.width,a.height}:StageRect{l,t,r-l+1,b-t+1};
    }
    boomer::State<Image> boomer_;
    FdVideo fdVideo_;
    uint64_t fdCombatStart_=~uint64_t(0);
    struct Rail {float x0,y0,x1,y1;unsigned repeat,speed,phase;};
    static constexpr Rail Rails[]{
        {42,316,228,283,99,5,0},{372,283,558,316,101,5,31},
        {56,316,544,316,119,6,53},{10,356,178,341,91,5,17},
        {422,341,590,356,89,5,69},{178,293,421,293,103,6,41},
        {98,358,502,358,113,6,81}
    };
    struct RailPixel {int16_t along=0,normal=0;uint8_t lane=0,alpha=0;};
    std::vector<RailPixel> fdMask_;
    std::vector<uint32_t> fdSky_;
    static void AddColor(uint32_t& dst,unsigned r,unsigned g,unsigned b){
        dst=0xff000000u|std::min(255u,(dst&255u)+r)|
            (std::min(255u,((dst>>8)&255u)+g)<<8)|
            (std::min(255u,((dst>>16)&255u)+b)<<16);
    }
    void PrepareFdMask(const Image& a){
        fdMask_.assign(a.pixels.size(),{});
        for(int y=0;y<a.height;++y)for(int x=0;x<a.width;++x){
            const size_t index=size_t(y)*a.width+x;const uint32_t c=a.pixels[index];
            const int r=int(c&255u),g=int((c>>8)&255u),b=int((c>>16)&255u);
            const int magenta=std::min(r-g,b-g);
            if(!(c>>24)||r<95||b<95||magenta<40)continue;
            auto& p=fdMask_[index];p.alpha=uint8_t((c>>24)*unsigned(std::clamp((magenta-32)*5,0,255))/255u);
            const float fx=float(x)*600/a.width,fy=float(y)*368/a.height;
            float best=1.0e30f;
            for(unsigned n=0;n<7;++n){
                const auto& l=Rails[n];const float dx=l.x1-l.x0,dy=l.y1-l.y0,len=std::sqrt(dx*dx+dy*dy);
                const float ax=fx-l.x0,ay=fy-l.y0;
                const float along=(ax*dx+ay*dy)/len,normal=(ay*dx-ax*dy)/len;
                const float outside=along-std::clamp(along,0.f,len),distance=normal*normal+outside*outside*4;
                if(distance<best){best=distance;p.lane=uint8_t(n);p.along=int16_t(std::lround(along));p.normal=int16_t(std::lround(normal));}
            }
        }
    }
    void DrawFdMask(const Image& a,int x,int y,int h,unsigned elapsed){
        if(fdMask_.size()!=a.pixels.size()||h<=0)return;
        for(int py=std::max(0,y);py<std::min(H,y+h);++py)for(int px=std::max(0,x);px<std::min(W,x+WorldW);++px){
            const int sx=int(int64_t(px-x)*a.width/WorldW),sy=int(int64_t(py-y)*a.height/h);
            const size_t i=size_t(sy)*a.width+sx;const auto& p=fdMask_[i];if(!p.alpha)continue;
            const auto& lane=Rails[p.lane];const int cross=std::clamp(int(p.normal),-20,20);
            const int advance=int((elapsed/lane.speed+lane.phase)%lane.repeat);
            const int pos=Mod(p.along-advance-cross/2,int(lane.repeat));
            const int front=std::max(0,5+cross/3),back=std::max(front+1,37+cross/2);
            if(pos<front||pos>=back)continue;
            const unsigned glow=unsigned(std::clamp(45+std::min(pos-front,back-1-pos)*38,0,255));
            const unsigned alpha=unsigned(p.alpha)*glow/255u,c=a.pixels[i];
            AddColor(pixels_[size_t(py)*W+px],(c&255u)*30u*alpha/25500u,
                ((c>>8)&255u)*30u*alpha/25500u,((c>>16)&255u)*30u*alpha/25500u);
        }
    }
    void PrepareFdSky(){
        fdSky_.resize(W*H);
        for(int y=0;y<H;++y)for(int x=0;x<W;++x){
            const int blue=std::max(0,100-std::abs(x-238)*100/270);
            const int red=std::max(0,100-std::abs(x-82)*100/190);
            fdSky_[size_t(y)*W+x]=0xff000000u|unsigned(3+red/15+y/110)|
                (unsigned(4+blue/25)<<8)|(unsigned(13+blue/9+(H-y)/90)<<16);
        }
    }
    void DrawFdSky(int cameraX,int cameraY,unsigned elapsed){
        std::copy(fdSky_.begin(),fdSky_.end(),pixels_.begin());
        const unsigned status=camera_.phase;
        if(status<8u)fdCombatStart_=~uint64_t(0);
        else if(fdCombatStart_==~uint64_t(0)||frame_<fdCombatStart_)fdCombatStart_=frame_;
        if(fdCombatStart_!=~uint64_t(0))fdVideo_.Paint(frame_-fdCombatStart_,pixels_);
        unsigned seed=0xf1a1d357u;const auto next=[&](){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;};
        const auto dot=[&](int x,int y,unsigned r,unsigned g,unsigned b,unsigned strength){
            if(x>=0&&x<W&&y>=0&&y<H)AddColor(pixels_[size_t(y)*W+x],r*strength/255,g*strength/255,b*strength/255);
        };
        for(int depth=0;depth<3;++depth)for(int i=0;i<(depth==0?180:depth==1?125:85);++i){
            const int wx=int(next()%1152u),wy=int(next()%H);
            const unsigned choice=next()%100u,phase=next()%251u;
            const int parallax=1<<depth,drift=int(elapsed/(depth==0?480u:depth==1?290u:175u));
            const int x=Mod(wx-cameraX*parallax/8-drift,1152);
            if(x>=W)continue;
            const int y=Mod(wy-(cameraY-256)*parallax/16,H);
            const unsigned period=46+phase%91,t=(elapsed+phase*11)%period;
            const unsigned triangle=t<period/2?t*2:(period-t)*2;
            const unsigned core=std::min(255u,56u+triangle*185u/period+(depth==2?40u:0u));
            const unsigned r=choice<48?87u:choice<91?255u:224u,g=choice<48?143u:choice<91?68u:222u,b=choice>=48&&choice<91?119u:255u;
            if(depth>=1){dot(x-1,y,r,g,b,core/5);dot(x+1,y,r,g,b,core/5);dot(x,y-1,r,g,b,core/5);dot(x,y+1,r,g,b,core/5);}
            if(depth==2){dot(x-2,y,r,g,b,core/12);dot(x+2,y,r,g,b,core/12);}
            dot(x,y,r,g,b,core);
        }
    }
    static std::vector<int> Ints(const std::string& row){
        std::vector<int> out;for(const auto& n:Fields(row,','))out.push_back(std::stoi(n));return out;
    }
    std::vector<uint32_t> pixels_;
    unsigned id_=0;
    StageCamera camera_{};
    uint64_t frame_=0,painted_=~uint64_t(0),entered_=~uint64_t(0);
    unsigned profileCount_=0;
    double profileSum_=0,profileMax_=0,lastPaintMs_=0;
    int groundX_=-81,groundY_=0,groundW_=1106,groundH_=471,cropStart_=205;
    static std::vector<std::string> Fields(const std::string& s,char sep='\t'){
        std::vector<std::string> fields;std::istringstream in(s);std::string f;
        while(std::getline(in,f,sep))fields.push_back(f);
        return fields;
    }
    static Image Png(const std::string& path){
        Image a=LoadPng(path.c_str());if(!a.Valid())throw std::runtime_error("missing stage PNG: "+path);return a;
    }
    static Image Xrga(const std::string& path){
        const auto bytes=ReadBytes(FindAsset(path.c_str()));
        if(bytes.size()<12||std::memcmp(bytes.data(),"XRGA",4)!=0)throw std::runtime_error("invalid XRGA: "+path);
        const auto u32=[&](size_t i){return uint32_t(bytes[i])|(uint32_t(bytes[i+1])<<8)|(uint32_t(bytes[i+2])<<16)|(uint32_t(bytes[i+3])<<24);};
        const auto w=u32(4),h=u32(8);
        if(!w||!h||w>16384||h>16384||uint64_t(w)*h*4u+12u!=bytes.size())
            throw std::runtime_error("bad XRGA dimensions: "+path);
        Image result;result.width=int(w);result.height=int(h);result.pixels.resize(size_t(w)*h);
        for(size_t i=0;i<result.pixels.size();++i)result.pixels[i]=Pixel(bytes.data()+12+4*i);
        return result;
    }
    void Add(const std::string& file,const std::string& role,int x=0,int y=0,const std::string& group={}){
        layers_.push_back({Png(file),role,group,x,y});
    }
    static std::string HondaPref(){
        if(char* p=SDL_GetPrefPath("XMVSF","Stages")){
            std::string path=std::string(p)+"honda_placement.tsv";SDL_free(p);return path;
        }
        return {};
    }
    static std::string HondaKey(const Layer& l){
        return (l.role=="ground"||l.role=="poolfront")?"foreground":l.group;
    }
    void SaveHonda(){
        const auto path=HondaPref();if(path.empty())return;
        std::ofstream out(path,std::ios::trunc);
        for(const auto& [key,pos]:hondaOffsets_)out<<key<<'\t'<<pos.first<<'\t'<<pos.second<<'\n';
    }
    void UpdateHondaCameraLimit(){
        const auto* bg=Find("background");if(!bg)return;
        const auto it=hondaOffsets_.find(HondaKey(*bg));
        const int dy=it==hondaOffsets_.end()?0:it->second.second;
        const auto extra=hondaOffsets_.find("@camera");
        const int adjustment=extra==hondaOffsets_.end()?0:extra->second.first;
        hondaCameraMin_=std::clamp(HondaMinCameraY(bg->image.height,hondaBottomPad_,
            bg->y+dy,hondaFirstArtRow_)+adjustment,-14,256);
    }
    void LoadHondaEffects(){
        const auto* ground=Find("ground");const auto* bg=Find("background");
        if(!ground||!bg)return;
        const auto& g=ground->image;const auto& b=bg->image;
        if(g.width!=870||g.height!=471||b.width!=870||b.height!=471)return;
        using namespace honda_fx;
        const std::string root="../cps1_extractor/exports/sf2hf/stages/01_E_Honda/native_effects/";
        std::array<Image,4> water;std::array<Image,3> face;
        for(unsigned n=0;n<water.size();++n){
            water[n]=Png(root+"water_0"+std::to_string(n)+".png");
            if(water[n].width!=336||water[n].height!=16)throw std::runtime_error("Honda water dimensions");
        }
        for(unsigned n=0;n<face.size();++n){
            face[n]=Png(root+"mural_0"+std::to_string(n)+".png");
            if(face[n].width!=96||face[n].height!=96)throw std::runtime_error("Honda mural dimensions");
        }
        const auto matches=[](const Image& layer,const Image& patch,int x,int y){
            unsigned hit=0,total=0;
            for(int yy=0;yy<patch.height;++yy)for(int xx=0;xx<patch.width;++xx){
                const auto c=patch.pixels[size_t(yy)*patch.width+xx];if(!(c>>24))continue;
                ++total;hit+=c==layer.pixels[size_t(y+yy)*layer.width+x+xx];
            }
            return total&&hit*100u>=total*95u;
        };
        if(!matches(g,water[0],WaterX,WaterY)||!matches(b,face[0],FaceX,FaceY)){
            std::fprintf(stderr,"Honda effects: registration differs; leaving alternate art unchanged\n");return;
        }
        // Register to the authored parent layers, not independent screen coordinates.
        hondaWater_=std::move(water);hondaFace_=std::move(face);
        for(const auto& copy:Copies){
            for(int yy=271;yy<375;++yy)for(int xx=309;xx<533;++xx){
                const auto src=b.pixels[size_t(yy)*b.width+xx];
                if(!SunInk(src))continue;
                const int px=xx+copy.x,py=yy+copy.y;
                if(px<0||px>=b.width||py<0||py>=b.height)continue;
                const auto local=b.pixels[size_t(py)*b.width+px];
                if(local>>24)hondaSun_.push_back({px,py,local});
            }
        }
        std::fprintf(stderr,"Honda effects: native water and mural registered; %zu sun pixels\n",hondaSun_.size());
    }
    void LoadHonda(){
        auto specs=honda_assets::Layers();
        for(const auto& a:specs)Add(a.file,a.role,a.x,a.y,a.file);
        // Shared registration; only transparent rows of the actual ground
        // contribute automatic bottom padding. Do not crop opaque artwork.
        const auto* ground=Find("ground");
        if(!ground||ground->image.width<WorldW)throw std::runtime_error("Honda ground does not cover 768px");
        const auto& a=ground->image;
        for(int yy=a.height-1;yy>=0;--yy){
            const auto row=a.pixels.begin()+size_t(yy)*a.width;
            if(std::any_of(row,row+a.width,[](uint32_t c){return (c>>24)!=0;}))break;
            ++hondaBottomPad_;
        }
        const auto path=HondaPref();
        std::ifstream in(path);std::string line;
        while(std::getline(in,line)){
            const auto f=Fields(line);if(f.size()!=3)continue;
            try{hondaOffsets_[f[0]]={std::clamp(std::stoi(f[1]),-1024,1024),std::clamp(std::stoi(f[2]),-1024,1024)};}catch(...){}
        }
        // Measure the authored background, not the extractor's original
        // 1024x512 atlas. Only fully transparent leading rows count as padding.
        if(const auto* bg=Find("background")){
            const auto& image=bg->image;
            for(int row=0;row<image.height;++row){
                const auto start=image.pixels.begin()+size_t(row)*image.width;
                if(std::any_of(start,start+image.width,[](uint32_t c){return (c>>24)!=0;}))break;
                ++hondaFirstArtRow_;
            }
        }
        LoadHondaEffects();
        UpdateHondaCameraLimit();
        std::fprintf(stderr,"Honda vertical camera limit y=%d (upward travel %d)\n",hondaCameraMin_,256-hondaCameraMin_);
        std::fprintf(stderr,"XMVSF Honda loaded: %zu layers, ground bottom padding %d. F8 alignment, Tab selects, arrows nudge.\n",layers_.size(),hondaBottomPad_);
        for(const auto& l:layers_)std::fprintf(stderr,"Honda %s: %s %dx%d\n",l.role.c_str(),l.group.c_str(),l.image.width,l.image.height);
    }
    void DrawHonda(int x,int y,unsigned elapsed){
        // Backdrop parallax; foreground pool and floor share full donor
        // camera and one placement offset. All art stays at 1:1 CPS2 scale.
        for(const auto& l:layers_){
            const auto it=hondaOffsets_.find(HondaKey(l));
            const auto offset=it==hondaOffsets_.end()?std::pair<int,int>{}:it->second;
            const auto r=HondaLayerRect(l.image.width,l.image.height,x,y,
                l.role=="background"?45:100,hondaBottomPad_,l.x+offset.first,l.y+offset.second);
            Draw(l.image,r.x,r.y);
            const bool win=hondaClock_.victory;
            const unsigned t=hondaClock_.Elapsed(frame_,elapsed);
            if(l.role=="ground"&&hondaWater_[0].Valid()){
                const auto& a=hondaWater_[honda_fx::WaterFrame(elapsed)];
                Draw(a,r.x+honda_fx::WaterX,r.y+honda_fx::WaterY);
            }
            if(l.role=="background"&&hondaFace_[0].Valid()){
                const auto& a=hondaFace_[honda_fx::FaceFrame(t,win)];
                const auto& original=hondaFace_[0];
                for(const auto& copy:honda_fx::Copies){
                    // Only changed native pixels; preserve the authored wall
                    // and its graded upper copies outside the animation.
                    for(int yy=0;yy<96;++yy)for(int xx=0;xx<96;++xx){
                        const int lx=honda_fx::FaceX+copy.x+xx,ly=honda_fx::FaceY+copy.y+yy;
                        const int px=r.x+lx,py=r.y+ly;
                        if(lx<0||lx>=l.image.width||ly<0||ly>=l.image.height||px<0||px>=W||py<0||py>=H)continue;
                        const size_t i=size_t(yy)*96+xx;
                        const auto old=original.pixels[i],next=a.pixels[i];
                        if(old==next||!(next>>24))continue;
                        uint32_t color=next;
                        if(copy.x||copy.y){
                            const auto local=l.image.pixels[size_t(ly)*l.image.width+lx];
                            if(!(local>>24))continue;
                            color=next&0xff000000u;
                            for(unsigned shift:{0u,8u,16u}){
                                const int v=int((next>>shift)&255u)+int((local>>shift)&255u)-int((old>>shift)&255u);
                                color|=uint32_t(std::clamp(v,0,255))<<shift;
                            }
                        }
                        StageBlend(pixels_[size_t(py)*W+px],color,255,255);
                    }
                }
                for(const auto& p:hondaSun_){
                    const int px=r.x+p.x,py=r.y+p.y;
                    if(px>=0&&px<W&&py>=0&&py<H)
                        pixels_[size_t(py)*W+px]=honda_fx::SunColor(p.color,t,win);
                }
            }
        }
    }
    void Manifest(const std::string& root,bool guile){
        std::ifstream in(FindAsset((root+"manifest.tsv").c_str()));
        if(!in)throw std::runtime_error("stage manifest missing: "+root);
        std::string line;while(std::getline(in,line)){
            auto f=Fields(line);if(f.empty())continue;
            if(guile&&f[0]=="GROUND"&&f.size()>=5){
                groundX_=std::stoi(f[1]);groundY_=std::stoi(f[2]);groundW_=std::stoi(f[3]);groundH_=std::stoi(f[4]);
            }else if(guile&&f[0]=="VIEW"&&f.size()>=4)cropStart_=std::stoi(f[3]);
            else if(f[0]=="LAYER"){
                if(guile&&f.size()>=9)Add(root+f[8],f[1],std::stoi(f[4]),std::stoi(f[5]),f[2]);
                if(!guile&&f.size()>=8)Add(root+f[7],f[1],std::stoi(f[3]),std::stoi(f[4]));
            }
        }
        if(layers_.empty())throw std::runtime_error("empty stage manifest");
        if(guile)for(size_t i=0;i<layers_.size();++i)
            if(layers_[i].role=="actor")guileActors_[layers_[i].group].push_back(i);
    }
    void LoadPose(const std::string& root,const char* name,PoseSheet& p){
        std::ifstream in(FindAsset((root+name).c_str()));
        std::string line;while(std::getline(in,line)){
            auto f=Fields(line);if(f.empty())continue;
            if((f[0]=="CHIMNEY"||f[0]=="POSES")&&f.size()==8){
                p.image=Xrga(root+f[1]);p.x=std::stoi(f[2]);p.y=std::stoi(f[3]);p.w=std::stoi(f[4]);p.h=std::stoi(f[5]);
            }else if(f[0]=="CYCLE"&&f.size()==2)p.cycle=Ints(f[1]);
        }
    }
    void LoadWily(){
        const std::string root="../runtime/stable/assets/xmvsf/wily75/";
        std::ifstream in(FindAsset((root+"manifest.tsv").c_str()));
        if(!in)throw std::runtime_error("Wily manifest missing");
        auto kind=[](const std::string& s){return s=="upper"?0:s=="left"?1:2;};
        std::string line;while(std::getline(in,line)){
            auto f=Fields(line);if(f.empty()||f[0][0]=='#')continue;
            if(f[0]=="PARALLAX"&&f.size()==6){
                auto& l=wily_.at(size_t(std::stoi(f[1])-1));l.xs=std::stod(f[2]);l.ys=std::stod(f[3]);l.xoff=std::stod(f[4]);l.yoff=std::stod(f[5]);
            }else if(f[0]=="ATLAS"&&f.size()==8){
                auto& a=wily_.at(size_t(std::stoi(f[1])-1)).atlas.at(size_t(kind(f[2])));
                a.x=std::stoi(f[3]);a.y=std::stoi(f[4]);a.base=Xrga(root+f[5]);a.sheet=Xrga(root+f[6]);a.columns=std::max(1,std::stoi(f[7]));
            }else if(f[0]=="CELL_BASE"&&f.size()==7){
                auto& a=wily_.at(size_t(std::stoi(f[1])-1)).atlas[2];
                auto states=Fields(f[6],',');int state=-1;
                if(!states.empty())state=std::stoi(states.front());
                a.cells.push_back({std::stoi(f[2]),std::stoi(f[3]),std::stoi(f[4]),std::stoi(f[5]),state});
            }else if(f[0]=="CELL_KEYS"&&f.size()==6){
                auto& a=wily_.at(size_t(std::stoi(f[1])-1)).atlas.at(size_t(kind(f[2])));
                auto states=Fields(f[5],',');int state=-1;
                if(!states.empty()){auto pair=Fields(states.front(),':');if(pair.size()==2)state=std::stoi(pair[1]);}
                a.cells.push_back({std::stoi(f[3]),std::stoi(f[4]),16,16,state});
            }else if(f[0]=="ACTOR62"&&f.size()==5){
                wilyActors_.push_back({Xrga(root+f[2]),"", "",std::stoi(f[3]),std::stoi(f[4])});
            }else if(f[0]=="SKY_BACKFILL"&&f.size()==6){
                skyFill_={Xrga(root+f[1]),"", "",std::stoi(f[2]),std::stoi(f[3])};
            }else if(f[0]=="NATURAL_PATCH"&&f.size()==4){
                natural_={Xrga(root+f[3]),"", "",std::stoi(f[1]),std::stoi(f[2])};
            }
        }
        std::ifstream cycle(FindAsset((root+"upper_factory_cycle.tsv").c_str()));
        while(std::getline(cycle,line)){
            auto f=Fields(line);if(f.size()!=3||f[0].empty()||f[0][0]=='#')continue;
            auto states=Ints(f[2]);if(states.size()==28)factoryCycle_[{std::stoi(f[0]),std::stoi(f[1])}]=std::move(states);
        }
        // Resolve factory cell animation lookup once, not in each paint.
        for(const auto& c:wily_[0].atlas[2].cells){
            const auto it=factoryCycle_.find({c.x,c.y});
            if(it==factoryCycle_.end())continue;
            FactoryCell f{c,{}};
            std::copy(it->second.begin(),it->second.end(),f.states.begin());
            factoryCells_.push_back(f);
        }
        factoryCycle_.clear();
        LoadPose(root,"chimney_cycle.tsv",chimney_);
        LoadPose(root,"foreground_pose_cycle.tsv",vapor_);
        for(const auto& l:wily_)for(const auto& a:l.atlas)
            if(!a.base.Valid())throw std::runtime_error("incomplete Wily atlas");
    }
    void PrepareSigmaGlow(){
        auto& bg=layers_.front().image;
        // Cache endpoint colors once, not a hue conversion for every pixel
        // of every raster frame. The new foreground never enters this mask.
        sigmaHot_=bg;
        for(size_t i=0;i<bg.pixels.size();++i){
            const uint32_t source=bg.pixels[i];
            sigmaHot_.pixels[i]=SigmaGlowColor(source,true);
            bg.pixels[i]=SigmaGlowColor(source,false);
        }
    }
    void LoadSigma(){
        const std::string root="sigmastage/extracted/";
        std::ifstream in(FindAsset((root+"manifest.tsv").c_str()));std::string line;
        while(std::getline(in,line)){
            auto f=Fields(line);if(f.size()!=7||f[0]!="FRAME")continue;
            const auto path=FindAsset((root+f[2]).c_str());
            if(path.empty())continue;
            auto image=LoadPng((root+f[2]).c_str());
            if(image.Valid()&&image.width==std::stoi(f[5])&&image.height==std::stoi(f[6]))
                sigmaFrames_.push_back({std::move(image),f[1],"",std::stoi(f[3]),std::stoi(f[4])});
        }
        // Optional scenery actor: malformed exports never disable the stage.
        if(sigmaFrames_.size()!=19)sigmaFrames_.clear();
    }
    void Draw(const Image& a,int x,int y,int w=0,int h=0,int opacity=255,int hue=0,int coldPulse=0){
        if(!a.Valid())return;
        StageBlit(pixels_,W,H,a,{0,0,a.width,a.height},{x,y,w?w:a.width,h?h:a.height},255,opacity,false,hue,coldPulse);
    }
    void Flip(const Image& a,int x,int y,bool flip,int w=0,int h=0){
        if(!a.Valid())return;
        w=w?w:a.width;h=h?h:a.height;
        StageBlit(pixels_,W,H,a,{0,0,a.width,a.height},{x,y,w,h},255,255,flip);
    }
    const Layer* Sigma(const std::string& role)const{
        for(const auto& l:sigmaFrames_)if(l.role==role)return &l;return nullptr;
    }
    void DrawSigma(int x,int y,unsigned elapsed){
        if(sigmaFrames_.empty())return;
        reaper_.Update(elapsed);const auto& r=reaper_;
        constexpr double pi=3.141592653589793;
        const bool attack=r.motion==Reaper::Smash||r.motion==Reaper::Slash;
        const int foot=int(std::lround(374.0+(attack?0.0:12.0*std::sin(r.hoverFrame*2*pi/210.0))));
        const double breath=std::sin(r.hoverFrame*2*pi/186.0)+0.17*std::sin(r.hoverFrame*2*pi/113.0);
        const int bottom=9-y+foot;
        const auto draw=[&](const Layer& a,int left,int bot,bool flip,double breathe){
            const int w=std::max(1,int(std::lround(a.image.width*(1+0.008*breathe))));
            const int h=std::max(1,int(std::lround(a.image.height*(1+0.014*breathe))));
            Flip(a.image,left-x-(w-a.image.width)/2,bot-h,flip,w,h);
        };
        static constexpr unsigned seq[]{1,2,3,2,1};
        const Layer* pose=nullptr;
        if(r.motion==Reaper::Ball||r.motion==Reaper::Hold){
            const auto* body=Sigma("ball1body");if(!body)return;
            const int left=int(std::lround(r.x-body->image.width/2.0));const bool flip=r.facing>0;
            draw(*body,left,bottom,flip,breath);
            if(r.motion==Reaper::Ball){
                const auto* orb=Sigma("ball"+std::to_string(2+std::min(7u,r.modeFrame/7u)));
                if(orb){
                    const int dx=orb->x-body->x;
                    const int ox=left+(flip?body->image.width-dx-orb->image.width:dx);
                    const int ob=bottom-body->image.height+orb->y-body->y+orb->image.height;
                    draw(*orb,ox,ob,flip,0);
                }
            }
            return;
        }
        if(r.motion==Reaper::Idle)pose=Sigma("idle"+std::to_string(seq[(r.modeFrame/11u)%5u]));
        else if(r.motion==Reaper::Smash)pose=Sigma("smash"+std::to_string(1+std::min(3u,r.modeFrame/6u)));
        else pose=Sigma("slashrun"+std::to_string(4+seq[(r.modeFrame/6u)%5u]));
        if(pose)draw(*pose,int(std::lround(r.x-pose->image.width/2.0)),bottom,
            r.motion==Reaper::Idle?r.facing>0:r.facing<0,breath);
    }
    static bool LoadBoomerGif(boomer::Sprite<Image>& sprite,const char* name){
        const auto bytes=ReadBytes(FindAsset(name));
        if(bytes.empty())return false;
        int w=0,h=0,count=0,channels=0,*delays=nullptr;
        std::unique_ptr<stbi_uc,decltype(&stbi_image_free)> raw(
            stbi_load_gif_from_memory(bytes.data(),int(bytes.size()),&delays,&w,&h,&count,&channels,4),
            &stbi_image_free);
        std::unique_ptr<int,decltype(&stbi_image_free)> times(delays,&stbi_image_free);
        if(!raw||w<1||h<1||w>384||h>384||count<1||count>512)return false;
        for(int i=0;i<count;++i){
            const unsigned ms=unsigned(delays&&delays[i]>0?delays[i]:100);
            const unsigned ticks=unsigned(std::clamp((uint64_t(ms)*60+500)/1000,uint64_t(1),uint64_t(300)));
            if(!sprite.Add(FromRGBA(raw.get()+size_t(i)*w*h*4,w,h),ticks))return false;
        }
        return true;
    }
    void LoadBoomerSprites(){
        if(!LoadBoomerGif(boomer_.rotor,"boomerkuwanger/rotor.gif")||
           !LoadBoomerGif(boomer_.gun,"boomerkuwanger/triblaster.gif")||
           !LoadBoomerGif(boomer_.shot,"boomerkuwanger/triblaster_shot.gif")||
           !LoadBoomerGif(boomer_.bullet,"boomerkuwanger/triblaster_bullet.gif")||
           !boomer_.Ready())
            throw std::runtime_error("missing or invalid Boomer sprite animation");
        std::fprintf(stderr,"XMVSF Boomer sprites ready: 3 rotors, Triblasters, shots and bullets\n");
    }
    void DrawBoomerWalls(const Image& b,int x,int top,unsigned elapsed){
        if(!b.Valid()||b.width<2)return;
        const int srcMid=b.width/2,mid=kBoomerWallW/2;
        const int base=(WorldW-kBoomerWallW)/2-x;
        const int yy=Mod(top+WorldH-kBoomerWallH+int(elapsed/2),kBoomerWallH)-kBoomerWallH;
        for(int side=0;side<2;++side){
            const int sx=side?srcMid:0,sw=side?b.width-srcMid:srcMid;
            const int w=side?kBoomerWallW-mid:mid;
            const int edge=base+(side?mid+boomerSpread_:-boomerSpread_);
            const StageRect crop{sx,0,sw,b.height};
            for(int y=yy;y<H;y+=kBoomerWallH){
                if(side){
                    for(int px=edge;px<W;px+=w)if(px+w>0)
                        StageBlit(pixels_,W,H,b,crop,{px,y,w,kBoomerWallH});
                }else{
                    for(int px=edge;px+w>0;px-=w)if(px<W)
                        StageBlit(pixels_,W,H,b,crop,{px,y,w,kBoomerWallH});
                }
            }
        }
    }
    static int Mod(int a,int n){return ((a%n)+n)%n;}
    void Tile(const Image& a,int x,int y,bool vertical=false,int w=0,int h=0,int opacity=255,int hue=0){
        if(!a.Valid())return;
        w=w?w:a.width;h=h?h:a.height;if(w<=0||h<=0)return;
        const int top=vertical?Mod(y,h)-h:y;
        for(int yy=top;yy<H;yy+=h){
            for(int xx=Mod(x,w)-w;xx<W;xx+=w)Draw(a,xx,yy,w,h,opacity,hue);
            if(!vertical)break;
        }
    }
    const Layer* Find(const std::string& role)const{
        for(const auto& l:layers_)if(l.role==role)return &l;return nullptr;
    }
    void DrawPose(const PoseSheet& p,unsigned phase,int sx,int sy){
        if(!p.image.Valid()||p.cycle.empty()||p.w<1||p.h<1)return;
        const int n=p.cycle[phase%p.cycle.size()];
        if(n<0||p.w>p.image.width||n>=p.image.height/p.h)return;
        StageBlit(pixels_,W,H,p.image,{0,n*p.h,p.w,p.h},{p.x-sx,p.y-sy,p.w,p.h});
    }
    void DrawWily(int x,int y,unsigned elapsed){
        x=WilyCameraX(x);y=std::clamp(y,-14,256);
        for(size_t i=0;i<wily_.size();++i){
            const auto& l=wily_[i];
            const int sx=int(std::lround(l.xs*(i==0?std::min(x,222):x)+l.xoff));
            const int sy=int(std::lround(l.ys*y+l.yoff));
            if(i==0){
                Draw(skyFill_.image,l.atlas[0].x+skyFill_.x-sx,l.atlas[0].y+skyFill_.y-sy);
                Draw(natural_.image,natural_.x-sx,natural_.y-sy);
            }
            for(const auto& a:l.atlas){
                Draw(a.base,a.x-sx,a.y-sy);
                if(a.sheet.Valid())for(const auto& c:a.cells){
                    const int dx=a.x+c.x-sx,dy=a.y+c.y-sy;
                    if(c.state<0||dx>=W||dy>=H||dx+c.w<=0||dy+c.h<=0)continue;
                    const int tx=(c.state%a.columns)*16,ty=(c.state/a.columns)*16;
                    if(tx<0||ty<0||tx+c.w>a.sheet.width||ty+c.h>a.sheet.height)continue;
                    StageBlit(pixels_,W,H,a.sheet,{tx,ty,c.w,c.h},{dx,dy,c.w,c.h});
                }
            }
            if(i==0){
                // Donor-verified upper overlap and the shared 28-frame clock.
                const int alpha=std::clamp((224-y)*255/112,0,255);
                if(alpha){
                    const auto& upper=l.atlas[0];const auto& a=l.atlas[2];
                    const int cap=std::clamp(328-upper.y,0,upper.base.height);
                    if(cap)StageBlit(pixels_,W,H,upper.base,{0,0,upper.base.width,cap},
                        {upper.x-sx,upper.y-sy,upper.base.width,cap},255,alpha);
                    if(a.sheet.Valid())for(const auto& f:factoryCells_){
                        const auto& c=f.cell;
                        const int dx=a.x+c.x-sx,dy=a.y+c.y-256-sy;
                        if(dx>=W||dy>=H||dx+c.w<=0||dy+c.h<=0)continue;
                        const int state=f.states[elapsed%28u];
                        if(state<0)continue;
                        const int tx=(state%a.columns)*16,ty=(state/a.columns)*16;
                        if(tx+c.w>a.sheet.width||ty+c.h>a.sheet.height)continue;
                        StageBlit(pixels_,W,H,a.sheet,{tx,ty,c.w,c.h},{dx,dy,c.w,c.h},255,alpha);
                    }
                }
            }
            if(i==1)DrawPose(chimney_,elapsed,sx,sy);
            if(i==2)DrawPose(vapor_,(elapsed+20u)%45u,sx,sy);
        }
        if(!wilyActors_.empty()){
            const unsigned n=unsigned(wilyActors_.size()),period=n>1?2u*(n-1):1;
            const unsigned t=elapsed%period;
            const auto& a=wilyActors_[t<n?t:period-t];
            Draw(a.image,a.x-x,a.y-y);
        }
    }
    void Paint(int cameraX,int cameraY){
        const int x=std::clamp(cameraX,0,WorldW-W),y=std::clamp(cameraY,-14,256);
        const int top=H-WorldH+256-y;
        const unsigned elapsed=unsigned(frame_-entered_);
        pixels_.assign(W*H,id_==2?0xff170b09u:0xff1b1109u);
        if(id_==1)DrawWily(cameraX,y,elapsed);
        else if(id_==2){
            DrawFdSky(x,y,elapsed);
            const auto& a=layers_.front().image;const int h=(a.height*WorldW+a.width/2)/a.width;
            Draw(a,-x,H-h+256-y,WorldW,h);
            DrawFdMask(a,-x,H-h+256-y,h,elapsed);
        }else if(id_==4){
            const auto& bg=layers_[0].image;
            const auto& floor=layers_[1].image;
            const int h=std::max(WorldH,(bg.height*WorldW+bg.width/2)/bg.width);
            const auto r=SigmaBackgroundRect(WorldW,h,x,y);
            const int pulse=SigmaPulse(elapsed);
            Draw(bg,r.x,r.y,r.w,r.h,255,0,pulse);
            Draw(sigmaHot_,r.x,r.y,r.w,r.h,pulse,0,pulse);
            // Transparent foreground uses the same full-speed, bottom-
            // anchored donor camera as the original floor; no collision edit.
            Draw(floor,-x,top,WorldW,WorldH,255,0,pulse);
            DrawSigma(x,y,elapsed);
        }else if(id_==3){
            // Match the requested cyan field above the clouds, while
            // retaining the dark blue horizon below the sky artwork.
            constexpr uint32_t skyColor=0xffe4cf04u; // #04CFE4 in RGBA
            if(const auto* sky=Find("sky");sky&&sky->image.Valid()){
                const uint32_t horizon=sky->image.pixels.back();
                if(horizon>>24)std::fill(pixels_.begin(),pixels_.end(),horizon|0xff000000u);
                const int skyY=sky->y-groundY_+H-groundH_+256-y;
                std::fill_n(pixels_.begin(),size_t(std::clamp(skyY,0,H))*W,skyColor);
            }
            const int center=cropStart_+(WorldW-W)/2;
            const int crop=std::clamp(center+cameraX-296,0,std::max(0,groundW_-W));
            for(const char* role:{"sky","bg","ground"}){
                const auto* l=Find(role);if(!l)continue;
                const int px=l->x-groundX_-(l->role=="sky"?center+(crop-center)/5:l->role=="bg"?center+(crop-center)*45/100:crop);
                const int py=l->y-groundY_+H-groundH_+256-y;
                if(l->role=="sky")Tile(l->image,px-int(elapsed/18),py);
                else Draw(l->image,px,py);
            }
            for(const auto& [name,frames]:guileActors_){
                (void)name;const auto& l=layers_[frames[(elapsed/10)%frames.size()]];
                Draw(l.image,l.x-groundX_-crop,l.y-groundY_+H-groundH_+256-y);
            }
        }else if(id_==5){
            // Only the registered teal artwork is drawn. Never crossfade
            // mismatched A/B geometry; all three layers share one hue clock.
            const int hue=AkumaHueOffset(elapsed);
            for(int i=2;i>=0;--i){
                const auto& a=layers_[size_t(i)].image;
                const int rate=i==2?30:i==1?55:100;
                const int w=a.width,h=a.height;
                if(i==2){
                    const int tw=std::max(1,(w+1)/2),th=std::max(1,(h+1)/2);
                    Tile(a,(WorldW-tw)/2-x*rate/100+int(elapsed/10),top+(WorldH-th)/2+WorldH*30/100,false,tw,th,255,hue);
                }else if(i==1){
                    const auto r=AkumaMoonRect(w,h,x,y);
                    Draw(a,r.x,r.y,0,0,255,hue);
                }else Draw(a,(WorldW-w)/2-x*rate/100,H-h+256-y,0,0,255,hue);
            }
        }else if(id_==6){
            for(const char* role:{"skytop","skybottom","roof3","roof2","roof","ground"}){
                const auto* l=Find(role);if(!l)continue;
                int rate=l->role=="roof"?45:l->role=="roof2"?27:l->role=="roof3"?13:l->role=="skytop"?20:l->role=="skybottom"?28:100;
                int px=RyuParallaxX(l->x,cameraX,rate);
                if(l->role=="ground")px=-x;
                if(l->role=="skytop"||l->role=="skybottom")Tile(l->image,px+(l->role=="skytop"?-1:1)*int(elapsed/15),top+l->y);
                else Draw(l->image,px,top+l->y);
            }
        }else if(id_==18){
            vega_.Paint(pixels_,x,y,elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==17){
            balrog_.Paint(pixels_,x,y,elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==16){
            sagat_.Paint(pixels_,x,y,elapsed);
        }else if(id_==15){
            bison_.Paint(pixels_,x,y,elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==14){
            dhalsim_.Paint(pixels_,x,y,elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==13){
            zangief_.Paint(pixels_,x,y,elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==12){
            chun_.Paint(pixels_,x,HondaDisplayY(y,chun_fx::CameraMin),elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==11){
            ken_.Paint(pixels_,x,HondaDisplayY(y,ken_.MinCamera()),elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==10){
            blanka_.Paint(pixels_,x,HondaDisplayY(y,blanka_fx::CameraMin),elapsed,hondaClock_.victory,hondaClock_.Elapsed(frame_,elapsed));
        }else if(id_==9){
            DrawHonda(x,HondaDisplayY(y,hondaCameraMin_),elapsed);
        }else if(id_==8){
            // Back eyes fade A(0004) -> B(0003); water A(0002) -> B(0001).
            // Same 60% authored scale for all five images. The rear
            // remains screen-filling across the native super-jump range.
            CavePairBlit(pixels_,W,H,layers_[4].image,layers_[3].image,
                         CaveLayerRect(x,y,12,20),CaveFade(elapsed,360));
            CavePairBlit(pixels_,W,H,layers_[2].image,layers_[1].image,
                         CaveLayerRect(x,y,20,65),CaveFade(elapsed,120));
            const auto& ground=layers_[0].image;
            Draw(ground,-x,H-ground.height+256-y); // full native floor camera
        }else if(id_==7){
            const auto& a=layers_[0].image;const auto& b=layers_[1].image;const auto& c=layers_[2].image;
            // Sample authored A/B at their original texture density, but
            // retain the proven world rectangles. C uses minimal overhang
            // and gentle camera motion, independent of the wall elevator.
            constexpr int cw=W+24;
            const int ch=std::max(1,int((int64_t(c.height)*cw+c.width/2)/c.width));
            const int cx=(W-cw)/2-(x-(WorldW-W)/2)*6/100;
            const int cy=H-ch+(256-y)/5+int((elapsed/10)%unsigned(ch));
            Tile(c,cx,cy,true,cw,ch);
            boomer_.Update(elapsed,x,y);
            boomer_.DrawRotors(pixels_,elapsed,x,y);
            DrawBoomerWalls(b,x,top,elapsed);
            boomer_.DrawGuns(pixels_,elapsed,x,y);
            // Anchor the visible rear deck directly to native ground camera.
            // Do not stack a legacy placement-file Y offset on this new geometry.
            // The extended deck continues below the viewport without exposing the fascia.
            const int floorRear=top+WorldH-kBoomerFloorRearRise;
            StageBlit(pixels_,W,H,a,boomerFloorCrop_,
                {(WorldW-kBoomerFloorW)/2-x,floorRear,
                 kBoomerFloorW,kBoomerFloorH});
        }
    }
    const uint32_t* Line(int line){
        if(!id_||!camera_.active||line<0||line>=H)return nullptr;
        if(entered_==~uint64_t(0)||frame_<entered_)entered_=frame_;
        if(painted_!=frame_){
            static const bool profile=std::getenv("XMVSF_STAGE_PROFILE")!=nullptr;
            const auto start=profile?std::chrono::steady_clock::now():std::chrono::steady_clock::time_point{};
            Paint(camera_.x,camera_.y);painted_=frame_;
            if(profile){
                const double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();
                lastPaintMs_=ms;profileSum_+=ms;profileMax_=std::max(profileMax_,ms);
                if(++profileCount_==120){
                    std::fprintf(stderr,"XMVSF_STAGE_PROFILE id=%u frame=%llu paint_avg_ms=%.3f paint_max_ms=%.3f camera=%d,%d\n",
                        id_,static_cast<unsigned long long>(frame_),profileSum_/profileCount_,profileMax_,camera_.x,camera_.y);
                    profileCount_=0;profileSum_=profileMax_=0;
                }
            }
        }
        return pixels_.data()+size_t(line)*W;
    }
public:
    unsigned Id()const{return id_;}
    bool HondaAligning()const{return id_==9&&hondaAlign_&&camera_.active;}
    bool HondaKeyEvent(SDL_Scancode key,bool repeat){
        if(id_!=9||!camera_.active||layers_.empty())return false;
        if(key==SDL_SCANCODE_F8){
            if(!repeat){hondaAlign_=!hondaAlign_;SaveHonda();
                std::fprintf(stderr,"Honda alignment %s\n",hondaAlign_?"ON (Tab / arrows)":"OFF / saved");
                if(hondaAlign_){
                    const auto name=HondaKey(layers_[hondaSelected_]);const auto pos=hondaOffsets_[name];
                    std::fprintf(stderr,"Honda align %s (%d,%d)\n",name.c_str(),pos.first,pos.second);
                }}
            return true;
        }
        if(!hondaAlign_)return false;
        if(key==SDL_SCANCODE_PAGEUP||key==SDL_SCANCODE_PAGEDOWN){
            auto& extra=hondaOffsets_["@camera"].first;
            extra=std::clamp(extra+(key==SDL_SCANCODE_PAGEDOWN?1:-1),0,270);
            UpdateHondaCameraLimit();painted_=~uint64_t(0);SaveHonda();
            std::fprintf(stderr,"Honda camera top y=%d (travel %d)\n",hondaCameraMin_,256-hondaCameraMin_);
            return true;
        }
        if(key==SDL_SCANCODE_TAB){
            if(!repeat){
                const auto old=HondaKey(layers_[hondaSelected_]);
                for(size_t i=0;i<layers_.size();++i){
                    hondaSelected_=(hondaSelected_+1)%layers_.size();
                    if(HondaKey(layers_[hondaSelected_])!=old)break;
                }
                const auto name=HondaKey(layers_[hondaSelected_]);
                const auto pos=hondaOffsets_[name];
                std::fprintf(stderr,"Honda align %s (%d,%d)\n",name.c_str(),pos.first,pos.second);
            }
            return true;
        }
        int dx=0,dy=0;
        if(key==SDL_SCANCODE_LEFT)dx=-1;else if(key==SDL_SCANCODE_RIGHT)dx=1;
        else if(key==SDL_SCANCODE_UP)dy=-1;else if(key==SDL_SCANCODE_DOWN)dy=1;
        else return false;
        const auto name=HondaKey(layers_[hondaSelected_]);auto& pos=hondaOffsets_[name];
        pos.first=std::clamp(pos.first+dx,-1024,1024);pos.second=std::clamp(pos.second+dy,-1024,1024);
        UpdateHondaCameraLimit();painted_=~uint64_t(0);SaveHonda();
        std::fprintf(stderr,"Honda align %s (%d,%d)\n",name.c_str(),pos.first,pos.second);
        return true;
    }
    double LastPaintMs()const{return lastPaintMs_;}
    void Clear(){flash_.Reset();stageVisible_.fill(false);stageEffects_.fill({});vega_.Clear();balrog_.Clear();sagat_.Clear();bison_.Clear();dhalsim_.Clear();zangief_.Clear();chun_.Clear();ken_.Clear();blanka_.Clear();hondaWater_={};hondaFace_={};hondaSun_.clear();hondaClock_.Reset();hondaTraining_=false;hondaAlign_=false;hondaSelected_=0;hondaBottomPad_=hondaFirstArtRow_=0;hondaCameraMin_=-14;hondaOffsets_.clear();id_=0;layers_.clear();guileActors_.clear();wily_={};skyFill_={};natural_={};chimney_={};vapor_={};factoryCycle_.clear();factoryCells_.clear();wilyActors_.clear();sigmaFrames_.clear();sigmaHot_={};reaper_=Reaper{};boomerOffset_=boomerSpread_=0;boomer_={};fdVideo_.Clear();fdMask_.clear();fdSky_.clear();fdCombatStart_=~uint64_t(0);camera_={};profileCount_=0;profileSum_=profileMax_=lastPaintMs_=0;painted_=entered_=~uint64_t(0);}
    bool Select(unsigned id){
        Clear();if(!id)return true;
        try{
            switch(id){
            case 1:LoadWily();break;
            case 2:Add("finaldestination.png","platform");PrepareFdMask(layers_.front().image);PrepareFdSky();fdVideo_.Start();break;
            case 3:
                Manifest("guilestage/extracted/",true);
                // The exported sky contains a solid dark-blue strip at
                // its top. Recolor only those leading uniform rows in
                // memory; leave clouds, lower gradient and PNG intact.
                for(auto& l:layers_)if(l.role=="sky"&&l.image.Valid()){
                    auto& a=l.image;
                    const uint32_t padding=a.pixels.front();
                    for(int yy=0;yy<a.height;++yy){
                        auto row=a.pixels.begin()+size_t(yy)*a.width;
                        if(!std::all_of(row,row+a.width,[padding](uint32_t c){return c==padding;}))break;
                        std::fill(row,row+a.width,0xffe4cf04u);
                    }
                }
                break;
            case 4:
                Add("sigmastage/sigmastage.png","background");
                Add("sigmastage/sigmastagefloor.png","ground");
                if(layers_[1].image.width!=WorldW||layers_[1].image.height!=WorldH)
                    throw std::runtime_error("Sigma floor must be 768x471");
                PrepareSigmaGlow();LoadSigma();break;
            case 5:
                for(const char* name:{"sf3akuma1_a1.png","sf3akuma1_a2.png","sf3akuma1_a3.png"})
                    Add(std::string("sf3akuma/")+name,"layer");
                break;
            case 6:Manifest("ryustage/extracted/",false);Add("ryustage/ryustage.png","ground");break;
            case 7:
                // Preserve both the fitted and authored PNGs on disk.
                Add("boomerkuwanger/hires/a.png","layer");
                boomerFloorCrop_=BoomerFloorCrop(layers_.back().image);
                Add("boomerkuwanger/hires/b.png","layer");
                Add("boomerkuwanger/c.png","layer");
                LoadBoomerSprites();
                if(char* pref=SDL_GetPrefPath("XMVSF","Stages")){
                    std::ifstream in(std::string(pref)+"boomer_placement.txt");SDL_free(pref);
                    int yy=0,spread=0;if(in>>yy>>spread){
                        boomerOffset_=std::clamp(yy,-256,256);boomerSpread_=std::clamp(spread,-384,384);
                    }
                }
                break;
            case 9:LoadHonda();break;
            case 10:blanka_.Load([](const std::string& path){return Png(path);});break;
            case 11:ken_.Load([](const std::string& path){return Png(path);});break;
            case 12:chun_.Load([](const std::string& path){return Png(path);});break;
            case 13:zangief_.Load([](const std::string& path){return Png(path);});break;
            case 14:dhalsim_.Load([](const std::string& path){return Png(path);});break;
            case 15:bison_.Load([](const std::string& path){return Png(path);});break;
            case 16:sagat_.Load([](const std::string& path){return Png(path);});break;
            case 17:balrog_.Load([](const std::string& path){return Png(path);});break;
            case 18:vega_.Load([](const std::string& path){return Png(path);});break;
            case 8:
                for(const char* name:{"0000_groundA","0001_middleB","0002_middleA",
                                      "0003_bgB","0004_bgA"}){
                    Add(std::string("mvc2cave/extracted/mvc2cave_")+name+".png","layer");
                    const auto& image=layers_.back().image;
                    if(image.width!=WorldW||image.height!=WorldH)
                        throw std::runtime_error("Mystic Cavern layers must be 768x471");
                }
                {
                    // Prepare the scaled floor once, never rewrite its PNG.
                    auto& source=layers_[0].image;
                    Image scaled;
                    scaled.width=WorldW;scaled.height=kCaveArtH;
                    scaled.pixels.resize(size_t(WorldW)*kCaveArtH);
                    for(int yy=0;yy<kCaveArtH;++yy){
                        const size_t row=size_t(CaveNearest(yy,kCaveArtH,WorldH))*WorldW;
                        for(int xx=0;xx<WorldW;++xx)
                            scaled.pixels[size_t(yy)*WorldW+xx]=source.pixels[row+CaveFloorSourceX(xx)];
                    }
                    source=std::move(scaled);
                }
                break;
            default:return false;
            }
            id_=id;std::fprintf(stderr,"XMVSF custom stage %u loaded (native donor 05)\n",id_);return true;
        }catch(const std::exception& e){
            std::fprintf(stderr,"XMVSF custom stage %u unavailable: %s\n",id,e.what());Clear();return false;
        }
    }
    // Called at the actual OAM latch, before the visible raster starts.
    // Capture by value: never re-read live work RAM halfway through a picture.
    void SetTraining(bool enabled){hondaTraining_=enabled;}
    void Prepare(const uint8_t* ram,size_t size,uint64_t frame){
        camera_=StageCamera::Read(ram,size);
        stageVisible_.fill(false);stageEffects_.fill({});
        if(id_==9||id_==10||id_==11||id_==12||id_==13||id_==14||id_==15||id_==17||id_==18)hondaClock_.Observe(ram,size,camera_.active,hondaTraining_,frame);
        frame_=frame;painted_=~uint64_t(0);lastPaintMs_=0;
        if(!camera_.active){flash_.Reset();entered_=fdCombatStart_=~uint64_t(0);boomer_.Restart();}
    }
    static void Latch(void* self,const uint8_t* ram,size_t size,uint64_t frame){
        if(self)static_cast<CustomStage*>(self)->Prepare(ram,size,frame);
    }
    // Both CPS2 raster paths shift non-HUD world OBJ by exactly the
    // same amount as the background, without writing guest RAM or OAM.
    static int ObjectY(void* self){
        if(!self)return 0;
        const auto& s=*static_cast<CustomStage*>(self);
        if(!s.camera_.active)return 0;
        if(s.id_==11)return HondaObjectYShift(s.camera_.y,s.ken_.MinCamera());
        if(s.id_==10)return HondaObjectYShift(s.camera_.y,blanka_fx::CameraMin);
        return s.id_==9?HondaObjectYShift(s.camera_.y,s.hondaCameraMin_):0;
    }
    void PaintTopFog(uint32_t* dst,size_t count,unsigned width,unsigned height){
        if(id_==12&&camera_.active&&Line(0))chun_.PaintFog(dst,count,width,height,stageVisible_,stageEffects_);
    }
    static const uint32_t* ForegroundScanline(void* self,int line){
        if(!self)return nullptr;
        auto& s=*static_cast<CustomStage*>(self);
        if((s.id_!=11&&s.id_!=13)||!s.Line(line))return nullptr;
        const auto* source=s.id_==13?s.zangief_.ForegroundLine(line):s.ken_.ForegroundLine(line);
        return s.ApplyFlash(source,line,s.flashedForeground_);
    }
    static const uint32_t* Scanline(void* self,int line,const uint32_t* palette,bool visible){
        if(!self)return nullptr;
        auto& s=*static_cast<CustomStage*>(self);
        const auto* source=s.Line(line);
        if(!source)return nullptr;
        s.stageVisible_[line]=visible;
        s.stageEffects_[line]=s.flash_.Observe(palette,s.frame_,s.camera_.phase);
        return s.ApplyFlash(source,line,s.flashedBackground_);
    }
};
}
