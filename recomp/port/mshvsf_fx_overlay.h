// SDL3 presentation-only MSHVSF FX. One texture per original frame.
#pragma once
#include "xmvsf_home.h"
#include "present.h"
#include "../games/xmvsf/src/mshvsf_fx_events.h"
#include <array>
#include <fstream>
#include <string>
#include <vector>
#include <cmath>

namespace port::mshvsf_fx {
using cps2recomp::xmvsf_fx::Kind;
struct Clip {
    std::vector<SDL_Texture*> frames;
    int w=0,h=0,ax=0,ay=0;
};
class Layer {
    std::array<Clip,9> clips_{};
    SDL_Renderer* renderer_=nullptr;
    bool ready_=false;
    struct Charge {uint64_t birth=0;int x=0,y=0;bool active=false;};
    Charge charge_{};
    uint64_t observedFrame_=~uint64_t(0);
    bool streakVisible_=false,opening_=false;
    void ResetCharge(){charge_={};observedFrame_=~uint64_t(0);streakVisible_=opening_=false;}
    static int Slot(const std::string& id){
        const char* ids[]={"spark_A","spark_B","spark_C","spark_C_blue","ken_tatsu_blue",
            "hc_hit_blue","hc_charge_blue","hc_charge_oval","shin_bubble"};
        for(int i=0;i<9;++i)if(id==ids[i])return i;
        return -1;
    }
    static int Slot(Kind k){
        switch(k){
        case Kind::Light:return 0;case Kind::Medium:return 1;case Kind::Heavy:return 2;
        case Kind::SpecialPunch:return 3;case Kind::SpecialKick:return 4;case Kind::HyperHit:return 5;
        default:return -1;
        }
    }
    void DrawClip(int i,unsigned age,float x,float y,bool flip,const SDL_FRect& where,const SDL_FRect& view){
        if(i<0||i>=int(clips_.size()))return;
        const auto& c=clips_[i];if(age>=c.frames.size())return;
        const float sx=where.w/view.w,sy=where.h/view.h;
        const float left=x-(flip?c.w-c.ax:c.ax);
        SDL_FRect dst{where.x+(left-view.x)*sx,where.y+(y-c.ay-view.y)*sy,c.w*sx,c.h*sy};
        SDL_RenderTextureRotated(renderer_,c.frames[age],nullptr,&dst,0,nullptr,flip?SDL_FLIP_HORIZONTAL:SDL_FLIP_NONE);
    }
public:
    bool Ready()const{return ready_;}
    void Reset(){ResetCharge();}
    void Observe(const cps2recomp::Machine& m){
        if(!ready_||m.ram.size()<65536||m.ram[0x5000]!=8||
           m.ram[0x5100]==0||m.ram[0x5104]!=0||m.ram[0x5105]!=8){
            ResetCharge();return;
        }
        if(observedFrame_!=~uint64_t(0)&&m.frame<observedFrame_)ResetCharge();
        if(observedFrame_==m.frame)return;
        observedFrame_=m.frame;
        int x=0,y=0;bool opening=false;unsigned votes=0;
        const bool found=m.video.NativeChargeCenter(x,y,opening,votes);
        // The first frame the native streaks are actually in the displayed
        // list defines both start time and center. A fresh opening phase
        // may also restart a directly chained super.
        if(found&&(!streakVisible_||(opening&&!opening_))){
            if(!charge_.active||opening||m.frame-charge_.birth>=36){
                charge_={m.frame,x,y,true};
                if(cps2recomp::xmvsf_fx::Trace())
                    std::fprintf(stderr,"MSHVSF FX CHARGE anchor frame=%llu screen=%d,%d votes=%u\n",
                        static_cast<unsigned long long>(m.frame),x,y,votes);
            }
        }
        if(found&&charge_.active){charge_.x=x;charge_.y=y;}
        streakVisible_=found;opening_=found&&opening;
        if(charge_.active&&m.frame-charge_.birth>=36)charge_.active=false;
    }
    void Release(){
        ResetCharge();
        cps2recomp::xmvsf_fx::Enable(false);
        for(auto& c:clips_){for(auto* t:c.frames)SDL_DestroyTexture(t);c={};}
        renderer_=nullptr;ready_=false;
    }
    bool Load(SDL_Renderer* r){
        Release();if(!r)return false;renderer_=r;
        const std::string root="work/xmvsf/mshvsf_fx/";
        std::ifstream in(root+"clips.txt");std::string id;int w,h,ax,ay,n;
        while(in>>id>>w>>h>>ax>>ay>>n){
            const int slot=Slot(id);
            if(slot<0||w<=0||h<=0||w>1024||h>1024||n<=0||n>120||!clips_[slot].frames.empty()){
                Release();return false;
            }
            auto& clip=clips_[slot];clip.w=w;clip.h=h;clip.ax=ax;clip.ay=ay;
            for(int j=0;j<n;++j){
                const auto path=root+id+"/"+std::to_string(j)+".png";
                int iw=0,ih=0,channels=0;auto* rgba=stbi_load(path.c_str(),&iw,&ih,&channels,4);
                if(!rgba||iw!=w||ih!=h){stbi_image_free(rgba);Release();return false;}
                auto* t=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,w,h);
                if(!t||!SDL_UpdateTexture(t,nullptr,rgba,w*4)){
                    stbi_image_free(rgba);if(t)SDL_DestroyTexture(t);Release();return false;
                }
                stbi_image_free(rgba);SDL_SetTextureBlendMode(t,SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(t,SDL_SCALEMODE_NEAREST);clip.frames.push_back(t);
            }
        }
        for(const auto& c:clips_)if(c.frames.empty()){Release();return false;}
        ready_=true;cps2recomp::xmvsf_fx::Enable(true);return true;
    }
    void Paint(const cps2recomp::Machine& m,const SDL_FRect& where,const Zoomed* zoomed,int width,int height,int objectY){
        if(!ready_||!renderer_||m.ram.size()<65536||width!=384||height!=224||m.ram[0x5000]!=8)return;
        using namespace cps2recomp::xmvsf_fx;
        const auto word=[&](unsigned p){return static_cast<int16_t>((unsigned(m.ram[p])<<8)|m.ram[p+1]);};
        static constexpr int camera[16]={0x5340,0x5240,0x5240,0x52c0,0x5240,0x5240,0x5340,0x5240,
            0x52c0,0x52c0,0x5240,0x5240,0x5240,0x5240,0x5240,0x5240};
        const unsigned p=camera[m.ram[0x5113]&15u];
        const int cx=word(p+0xc)+64,cy=word(p+0x10)+15;
        const SDL_FRect view=zoomed?zoomed->view:SDL_FRect{0,0,float(width),float(height)};
        if(view.w<=0||view.h<=0)return;
        SDL_Rect prior{};const bool clipped=SDL_RenderClipEnabled(renderer_);
        SDL_GetRenderClipRect(renderer_,&prior);
        SDL_Rect clip{int(std::floor(where.x)),int(std::floor(where.y)),int(std::ceil(where.w)),int(std::ceil(where.h))};
        if(clipped){SDL_Rect intersect{};if(!SDL_GetRectIntersection(&clip,&prior,&intersect))return;clip=intersect;}
        SDL_SetRenderClipRect(renderer_,&clip);
        for(const auto& e:live){
            if(m.frame<e.birth)continue;
            unsigned age=unsigned(m.frame-e.birth);
            float x=float(e.x-cx),y=float(e.y-cy+objectY);
            DrawClip(Slot(e.kind),age,x,y,e.flip,where,view);
        }
        if(charge_.active&&m.frame>=charge_.birth){
            const unsigned age=unsigned(m.frame-charge_.birth);
            const float x=float(charge_.x),y=float(charge_.y+objectY);
            // Both layers converge at the same native screen-space point.
            // Do not mirror the asymmetric blue source around a guessed
            // caster location; its calibrated first-burst origin is fixed.
            DrawClip(6,age,x,y,false,where,view);
            if(age>=17)DrawClip(7,age-17,x,y,false,where,view);
        }
        SDL_SetRenderClipRect(renderer_,clipped?&prior:nullptr);
    }
};
} // namespace port::mshvsf_fx
