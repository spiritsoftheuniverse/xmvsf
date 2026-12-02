// XMVSF II custom stages: original FBNeo artwork, native donor camera,
// CPU background at CPS2 pixel resolution. No changes to the collision map.
#pragma once
#include "xmvsf_home.h"
#include <array>
#include <cmath>
#include <map>
#include <sstream>
#include <stdexcept>
#include <limits>

namespace port::xmvsf_home {
class CustomStage {
    static constexpr int W=384,H=224,WorldW=768,WorldH=471;
    struct Layer { Image image; std::string role,group; int x=0,y=0; };
    struct Cell { int x=0,y=0,w=16,h=16,state=-1; };
    struct Atlas { Image base,sheet; int x=0,y=0,columns=1; std::vector<Cell> cells; };
    struct WilyLayer { double xs=1,ys=1,xoff=0,yoff=0; std::array<Atlas,3> atlas; };
    std::vector<Layer> layers_;
    std::array<WilyLayer,3> wily_{};
    Layer skyFill_,natural_;
    struct PoseSheet { Image image; int x=0,y=0,w=0,h=0; std::vector<int> cycle; };
    PoseSheet chimney_,vapor_;
    std::map<std::pair<int,int>,std::vector<int>> factoryCycle_;
    std::vector<Layer> wilyActors_,sigmaFrames_;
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
    static std::vector<int> Ints(const std::string& row){
        std::vector<int> out;for(const auto& n:Fields(row,','))out.push_back(std::stoi(n));return out;
    }
    std::array<uint32_t,W*H> canvas_{};
    std::vector<uint32_t> pixels_;
    unsigned id_=0;
    const uint8_t* ram_=nullptr;
    size_t ramSize_=0;
    uint64_t frame_=0,painted_=~uint64_t(0),entered_=~uint64_t(0);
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
        LoadPose(root,"chimney_cycle.tsv",chimney_);
        LoadPose(root,"foreground_pose_cycle.tsv",vapor_);
        for(const auto& l:wily_)for(const auto& a:l.atlas)
            if(!a.base.Valid())throw std::runtime_error("incomplete Wily atlas");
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
    void Draw(const Image& a,int x,int y,int w=0,int h=0,int opacity=255){
        if(!a.Valid())return;
        Blit(pixels_,W,H,a,{0,0,a.width,a.height},{x,y,w?w:a.width,h?h:a.height},255,opacity);
    }
    void Flip(const Image& a,int x,int y,bool flip,int w=0,int h=0){
        if(!a.Valid())return;
        w=w?w:a.width;h=h?h:a.height;
        if(!flip){Draw(a,x,y,w,h);return;}
        const int x0=std::max(0,x),x1=std::min(W,x+w),y0=std::max(0,y),y1=std::min(H,y+h);
        for(int py=y0;py<y1;++py)for(int px=x0;px<x1;++px){
            const int sx=a.width-1-int(int64_t(px-x)*a.width/w),sy=int(int64_t(py-y)*a.height/h);
            Blend(pixels_[size_t(py)*W+px],a.pixels[size_t(sy)*a.width+sx]);
        }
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
    void DrawBoomerWalls(const Image& b,int x,int top,unsigned elapsed){
        if(!b.Valid()||b.width<2)return;
        const int mid=b.width/2,base=(WorldW-b.width)/2-x;
        const int yy=Mod(top+WorldH-b.height+int(elapsed/2),b.height)-b.height;
        for(int side=0;side<2;++side){
            const int sx=side?mid:0,w=side?b.width-mid:mid;
            const int edge=base+(side?mid+boomerSpread_:-boomerSpread_);
            for(int y=yy;y<H;y+=b.height){
                if(side){
                    for(int px=edge;px<W;px+=w)if(px+w>0)
                        Blit(pixels_,W,H,b,{sx,0,w,b.height},{px,y,w,b.height});
                }else{
                    for(int px=edge;px+w>0;px-=w)if(px<W)
                        Blit(pixels_,W,H,b,{sx,0,w,b.height},{px,y,w,b.height});
                }
            }
        }
    }
    static int Mod(int a,int n){return ((a%n)+n)%n;}
    void Tile(const Image& a,int x,int y,bool vertical=false,int w=0,int h=0,int opacity=255){
        if(!a.Valid())return;
        w=w?w:a.width;h=h?h:a.height;if(w<=0||h<=0)return;
        const int top=vertical?Mod(y,h)-h:y;
        for(int yy=top;yy<H;yy+=h){
            for(int xx=Mod(x,w)-w;xx<W;xx+=w)Draw(a,xx,yy,w,h,opacity);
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
        Blit(pixels_,W,H,p.image,{0,n*p.h,p.w,p.h},{p.x-sx,p.y-sy,p.w,p.h});
    }
    void DrawWily(int x,int y,unsigned elapsed){
        x=std::clamp(x,-64,317);y=std::clamp(y,-14,256);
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
                for(const auto& c:a.cells){
                    if(c.state<0||!a.sheet.Valid())continue;
                    const int tx=(c.state%a.columns)*16,ty=(c.state/a.columns)*16;
                    if(tx<0||ty<0||tx+c.w>a.sheet.width||ty+c.h>a.sheet.height)continue;
                    Blit(pixels_,W,H,a.sheet,{tx,ty,c.w,c.h},{a.x+c.x-sx,a.y+c.y-sy,c.w,c.h});
                }
            }
            if(i==0){
                // Donor-verified upper overlap and the shared 28-frame clock.
                const int alpha=std::clamp((224-y)*255/112,0,255);
                if(alpha){
                    const auto& upper=l.atlas[0];const auto& a=l.atlas[2];
                    const int cap=std::clamp(328-upper.y,0,upper.base.height);
                    if(cap)Blit(pixels_,W,H,upper.base,{0,0,upper.base.width,cap},
                        {upper.x-sx,upper.y-sy,upper.base.width,cap},255,alpha);
                    for(const auto& c:a.cells){
                        auto it=factoryCycle_.find({c.x,c.y});if(it==factoryCycle_.end())continue;
                        const int state=it->second[elapsed%28u];
                        if(state<0||!a.sheet.Valid())continue;
                        const int tx=(state%a.columns)*16,ty=(state/a.columns)*16;
                        if(tx+c.w>a.sheet.width||ty+c.h>a.sheet.height)continue;
                        Blit(pixels_,W,H,a.sheet,{tx,ty,c.w,c.h},
                            {a.x+c.x-sx,a.y+c.y-256-sy,c.w,c.h},255,alpha);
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
        else if(id_==2||id_==4){
            if(id_==2){
                // Deterministic three-depth star field behind the original platform.
                unsigned rng=0x52c213u;
                for(unsigned i=0;i<260;++i){
                    rng=rng*1664525u+1013904223u;const int px=Mod(int(rng%1152u)-x*int(i%3+1)/4-int(elapsed/5),1152);
                    rng=rng*1664525u+1013904223u;const int py=Mod(int(rng%224u)-(y-256)*int(i%3+1)/16,H);
                    if(px<W)pixels_[size_t(py)*W+px]=i%3==0?0xffb977e3u:i%3==1?0xffe0b888u:0xff594566u;
                }
            }
            const auto& a=layers_.front().image;const int h=(a.height*WorldW+a.width/2)/a.width;
            Draw(a,-x,H-h+256-y,WorldW,h);
            if(id_==4)DrawSigma(x,y,elapsed);
        }else if(id_==3){
            const int center=cropStart_+(WorldW-W)/2;
            const int crop=std::clamp(center+cameraX-296,0,std::max(0,groundW_-W));
            for(const char* role:{"sky","bg","ground"}){
                const auto* l=Find(role);if(!l)continue;
                const int px=l->x-groundX_-(l->role=="sky"?center+(crop-center)/5:l->role=="bg"?center+(crop-center)*45/100:crop);
                const int py=l->y-groundY_+H-groundH_+256-y;
                if(l->role=="sky")Tile(l->image,px-int(elapsed/18),py);
                else Draw(l->image,px,py);
            }
            std::map<std::string,std::vector<const Layer*>> actors;
            for(const auto& l:layers_)if(l.role=="actor")actors[l.group].push_back(&l);
            for(const auto& [name,frames]:actors){
                (void)name;const auto& l=*frames[(elapsed/10)%frames.size()];
                Draw(l.image,l.x-groundX_-crop,l.y-groundY_+H-groundH_+256-y);
            }
        }else if(id_==5){
            const unsigned blend=std::min(255u,elapsed>300u?(elapsed-300u)*255u/180u:0u);
            for(int i=2;i>=0;--i){
                for(unsigned bank=0;bank<2;++bank){
                    const auto& a=layers_[size_t(i)+bank*3].image;
                    const int rate=i==2?30:i==1?55:100;
                    const int w=a.width,h=a.height;
                    if(i==2){
                        const int tw=std::max(1,(w+1)/2),th=std::max(1,(h+1)/2);
                        Tile(a,(WorldW-tw)/2-x*rate/100+int(elapsed/10),top+(WorldH-th)/2+WorldH*30/100,false,tw,th,bank?int(blend):255);
                    }else Draw(a,(WorldW-w)/2-x*rate/100+(i==1?240:0),H-h+256-y,0,0,bank?int(blend):255);
                }
            }
        }else if(id_==6){
            for(const char* role:{"skytop","skybottom","roof3","roof2","roof","ground"}){
                const auto* l=Find(role);if(!l)continue;
                int rate=l->role=="roof"?45:l->role=="roof2"?27:l->role=="roof3"?13:l->role=="skytop"?20:l->role=="skybottom"?28:100;
                int px=l->x-192-(x-192)*rate/100;
                if(l->role=="ground")px=-x;
                if(l->role=="skytop"||l->role=="skybottom")Tile(l->image,px+(l->role=="skytop"?-1:1)*int(elapsed/15),top+l->y);
                else Draw(l->image,px,top+l->y);
            }
        }else if(id_==7){
            const auto& a=layers_[0].image;const auto& b=layers_[1].image;const auto& c=layers_[2].image;
            Tile(c,(WorldW-c.width)/2-x*30/100,top+WorldH-c.height+int(elapsed/5),true);
            DrawBoomerWalls(b,x,top,elapsed);
            Draw(a,(WorldW-a.width)/2-x,top+WorldH-a.height+boomerOffset_);
        }
        std::copy(pixels_.begin(),pixels_.end(),canvas_.begin());
    }
    int Word(size_t at)const{
        const unsigned word=unsigned(ram_[at])*256u+ram_[at+1];
        return word&0x8000u?int(word)-65536:int(word);
    }
    const uint32_t* Line(int line){
        if(!id_||!ram_||ramSize_<=0x5251u||line<0||line>=H)return nullptr;
        const unsigned phase=ram_[0x5000],step=unsigned(ram_[0x5104])*256u+ram_[0x5105];
        // Same stage-05 camera and lifecycle as the original SDL2 scenes.
        if(ram_[0x5113]!=5u||phase<2u||phase>12u||step<5u||step>8u){entered_=~uint64_t(0);return nullptr;}
        if(entered_==~uint64_t(0)||frame_<entered_)entered_=frame_;
        if(painted_!=frame_){Paint(Word(0x524c)+64,Word(0x5250));painted_=frame_;}
        return canvas_.data()+size_t(line)*W;
    }
public:
    unsigned Id()const{return id_;}
    void Clear(){id_=0;layers_.clear();wily_={};skyFill_={};natural_={};chimney_={};vapor_={};factoryCycle_.clear();wilyActors_.clear();sigmaFrames_.clear();reaper_=Reaper{};boomerOffset_=boomerSpread_=0;ram_=nullptr;painted_=entered_=~uint64_t(0);}
    bool Select(unsigned id){
        Clear();if(!id)return true;
        try{
            switch(id){
            case 1:LoadWily();break;
            case 2:Add("finaldestination.png","platform");break;
            case 3:Manifest("guilestage/extracted/",true);break;
            case 4:Add("sigmastage/sigmastage.png","base");LoadSigma();break;
            case 5:
                for(const char* name:{"sf3akuma1_a1.png","sf3akuma1_a2.png","sf3akuma1_a3.png",
                                      "sf3akuma1_b.png","sf3akuma1_b2.png","sf3akuma1_b3.png"})
                    Add(std::string("sf3akuma/")+name,"layer");
                break;
            case 6:Manifest("ryustage/extracted/",false);Add("ryustage/ryustage.png","ground");break;
            case 7:
                for(const char* name:{"a.png","b.png","c.png"})Add(std::string("boomerkuwanger/")+name,"layer");
                if(char* pref=SDL_GetPrefPath("XMVSF","Stages")){
                    std::ifstream in(std::string(pref)+"boomer_placement.txt");SDL_free(pref);
                    int yy=0,spread=0;if(in>>yy>>spread){
                        boomerOffset_=std::clamp(yy,-256,256);boomerSpread_=std::clamp(spread,-384,384);
                    }
                }
                break;
            default:return false;
            }
            id_=id;std::fprintf(stderr,"XMVSF custom stage %u loaded (native donor 05)\n",id_);return true;
        }catch(const std::exception& e){
            std::fprintf(stderr,"XMVSF custom stage %u unavailable: %s\n",id,e.what());Clear();return false;
        }
    }
    void Prepare(const uint8_t* ram,size_t size,uint64_t frame){
        ram_=ram;ramSize_=size;frame_=frame;
    }
    static const uint32_t* Scanline(void* self,int line){return self?static_cast<CustomStage*>(self)->Line(line):nullptr;}
};
}
