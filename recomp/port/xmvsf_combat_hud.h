// Authored 384x224 combat HUD. All gameplay readings are native, read-only.
#pragma once
#include "xmvsf_home.h"
#include "xmvsf_vs_handoff.h"
#include "../video/video.h"
#include "xmvsf_stun_bar.h"
#include "xmvsf_hud_faces.h"
#include "xmvsf_film_edge_dither.h"
#include <cmath>
#include <array>
#include <vector>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
namespace port::xmvsf_combat {
constexpr int W=384,H=224;
using xmvsf_home::Image;
using xmvsf_home::Rect;
inline unsigned word(const std::vector<uint8_t>& r,unsigned p){return unsigned(r[p])*256u+r[p+1];}
inline uint32_t rgba(unsigned r,unsigned g,unsigned b){return 0xff000000u|(b<<16)|(g<<8)|r;}
inline uint32_t light(uint32_t c,unsigned percent){
    return (c&0xff000000u)|((c&255u)*percent/100u)|
        ((((c>>8)&255u)*percent/100u)<<8)|((((c>>16)&255u)*percent/100u)<<16);
}
// distance is measured from the outside edge on both sides. Start
// gain at the largest distance (nearest the center), then grow outward.
inline constexpr unsigned HyperTier(unsigned level,unsigned gain,int distance,int first,int last){
    if(level>=3u)return 3u;
    const int span=last-first+1;
    const int filled=int((unsigned(span)*std::min(gain,144u)+143u)/144u);
    return level+unsigned(last-distance<filled);
}
// Level zero is part of the authored HUD, including its first shock.
// Paint's shared shock mask owns the visibility of all four numerals.
inline constexpr bool HyperDigitVisible(unsigned level,unsigned){
    return level<=3u;
}
static_assert(HyperTier(0,0,160,16,160)==0);
static_assert(HyperTier(0,72,160,16,160)==1&&HyperTier(0,72,16,16,160)==0);
static_assert(HyperTier(1,72,160,16,160)==2&&HyperTier(1,72,16,16,160)==1);
static_assert(HyperTier(2,144,16,16,160)==3&&HyperTier(3,0,16,16,160)==3);
static_assert(HyperDigitVisible(0,0)&&HyperDigitVisible(1,0)&&HyperDigitVisible(0,1));
struct Actor {unsigned id=0,pick=0,hp=0,red=0,nativeBank=0;int matchSlot=-1;};
inline unsigned ArcadeScore(const std::vector<uint8_t>& ram,unsigned side){
    // Native packed BCD long FF4204 / FF4604, cumulative across matches.
    const unsigned at=0x4204u+side*0x400u;
    unsigned total=0;
    for(unsigned i=0;i<4;++i){
        const unsigned b=ram[at+i];
        if((b>>4)>9u||(b&15u)>9u)return 0;
        total=total*100u+(b>>4)*10u+(b&15u);
    }
    return total;
}
struct Team {Actor point,reserve;unsigned oldPick=0;uint64_t swap=0;bool seeded=false;};
enum class Mode {Arcade,Training,Versus};
class Hud {
    Image bars_,braces_,timerBox_,timer_,tiny_,examples_,hcBrace_;
    std::array<Image,4> hcDigits_{};
    std::array<unsigned,2> hcLevel_{},hcGain_{};
    std::array<int,2> hcFirst_{},hcLast_{};
    bool hcReady_=false;
    struct HyperBounce {int emitter=-1;unsigned weight=0;};
    std::vector<HyperBounce> hcBounce_;
    xmvsf_home::Font points_;
    std::array<Rect,10> digits_{};
    std::vector<uint32_t> overlay_;
    Team teams_[2]{};
    xmvsf_hud_faces::Atlas faces_;
    int sparkleCenters_[2][2][2]{};
    unsigned wins_[2]{},clock_=99,trainingPoints_=0,pulsePhase_=0;
    unsigned arcadeScore_[2]{},joined_=0;
    bool ready_=false,stunArtReady_=false,active_=false,round_=false,awarded_=false;
    uint64_t frame_=0;
    Mode mode_=Mode::Arcade;
    static bool canvas(const Image& i){return i.Valid()&&i.width==W&&i.height==H;}
    static Actor Read(const std::vector<uint8_t>& r,unsigned p){
        return {word(r,p+0x52),unsigned(r[p+0x220]&1),std::min(144u,word(r,p+0x210)),std::min(144u,word(r,p+0x21a)),unsigned(r[p+0x217]&1u)};
    }
    static const char* Name(unsigned id){
        static constexpr const char* names[]={"Wolverine","Cyclops","Storm","Rogue","Gambit","Sabretooth","Juggernaut","Magneto","Apocalypse","Ryu","Ken","Chun-Li","Dhalsim","Zangief","Mr. Bison","Akuma","Charlie","Cammy","Chun-Li"};
        return !(id&1u)&&id<=36?names[id/2]:"";
    }
    void pixel(int x,int y,uint32_t c){
        if(x>=0&&x<W&&y>=0&&y<H&&(c>>24))overlay_[size_t(y)*W+x]=c;
    }
    void crop(const Image& src,Rect a,int dx,int dy,unsigned brightness=100){
        for(int y=0;y<a.h;++y)for(int x=0;x<a.w;++x)
            pixel(dx+x,dy+y,light(src.pixels[size_t(a.y+y)*src.width+a.x+x],brightness));
    }
    // Exact three inks sampled from the authored sf2timer.png.
    // Preserve glyph coverage/spacing; warm upper-left accents and
    // the existing outline become the purple shadow.
    void gradeTinyFont(){
        const auto original=tiny_.pixels;
        const auto face=[&](int x,int y){
            const uint32_t c=original[size_t(y)*tiny_.width+x];
            return (c>>24)&&(c&0x00ffffffu);
        };
        for(int y=0;y<tiny_.height;++y)for(int x=0;x<tiny_.width;++x){
            const size_t i=size_t(y)*tiny_.width+x;
            const uint32_t c=original[i];
            if(!(c>>24))continue;
            const uint32_t alpha=c&0xff000000u;
            if(!(c&0x00ffffffu)){tiny_.pixels[i]=alpha|0x0080102du;continue;}
            const bool top=y%7==0||!face(x,y-1);
            const bool left=x%7==0||!face(x-1,y);
            const bool warm=(c&0x00ffffffu)==0x00ffffffu&&
                (top||(left&&y%7<=2));
            tiny_.pixels[i]=alpha|(warm?0x0000c0f0u:0x0000f8d5u);
        }
    }
    static int TinyIndex(unsigned c){
        if(c>='A'&&c<='Z')return int(c-'A');
        if(c>='a'&&c<='z')return 26+int(c-'a');
        if(c>='0'&&c<='9')return 52+int(c-'0');
        if(c=='/')return 82;
        if(c=='\\')return 81;
        return -1;
    }
    Rect TinyGlyph(unsigned c)const{
        const int n=TinyIndex(c);if(n<0)return {};
        const int bx=n%8*7,by=n/8*7;int l=7,r=-1;
        for(int y=0;y<7;++y)for(int x=0;x<7;++x)
            if(tiny_.pixels[size_t(by+y)*tiny_.width+bx+x]>>24){l=std::min(l,x);r=std::max(r,x);}
        return r>=l?Rect{bx+l,by,r-l+1,7}:Rect{};
    }
    int TinyWidth(const char* s)const{
        int n=0;for(;*s;++s){auto g=TinyGlyph((unsigned char)*s);n+=g.w?g.w+1:4;}return std::max(0,n-1);
    }
    void name(const char* s,int x,int y,bool right,unsigned bright){
        if(right)x-=TinyWidth(s);
        for(;*s;++s){
            auto g=TinyGlyph((unsigned char)*s);
            if(g.w){crop(tiny_,g,x,y,bright);x+=g.w+1;}
            else {if(*s=='-'||*s=='.'){pixel(x+1,y+4,light(rgba(213,248,0),bright));if(*s=='-')pixel(x+2,y+4,light(rgba(213,248,0),bright));}x+=4;}
        }
    }
    void bar(unsigned side,const Actor& a,bool lower,int dx,int dy,int heightMix){
        // Left authored braces are mirrored in the art itself, not resampled.
        const int y0=lower?31:19,y1=lower?38:29;
        const int x0=side?200:0,x1=side?W:184;
        const unsigned bright=unsigned(100-heightMix*30/100);
        for(int y=y0;y<=y1;++y)for(int x=x0;x<x1;++x){
            uint32_t c=braces_.pixels[size_t(y)*W+x];
            if(c>>24)pixel(x+dx,y+dy,light(0xffffffffu,bright));
        }
        const int top=lower?33:21,rows=lower?4:7;
        const unsigned hp=a.hp,red=std::max(a.hp,a.red);
        // Match the native recovery source to the character identity, not
        // the current active/reserve row. Follow the animated tag offsets.
        const int middle=(rows-1)/2;
        const int tipX=(lower?18:30)-middle+int(hp?hp-1:0);
        sparkleCenters_[side][a.pick][0]=(side?383-tipX:tipX)+dx;
        sparkleCenters_[side][a.pick][1]=top+middle+dy;
        // Source row is exactly 144 pixels, with a single lighter inner tip.
        const uint32_t yellow=lower?bars_.pixels[33*W+18]:bars_.pixels[21*W+30];
        const uint32_t tip=lower?bars_.pixels[33*W+161]:bars_.pixels[21*W+173];
        const uint32_t damage=lower?bars_.pixels[33*W+232]:bars_.pixels[21*W+231];
        for(int row=0;row<rows;++row){
            const int outer=lower?18-row:30-row;
            for(unsigned k=0;k<144;++k){
                const int x=side?383-outer-int(k):outer+int(k);
                uint32_t c=0;
                if(k<hp)c=(k+1==hp)?tip:yellow;
                else if(k<red)c=damage;
                if(c)pixel(x+dx,top+row+dy,c); // source-authored top/bottom bar colors
            }
        }
        // Names occupy the same authored text rows. Draw after the bars.
        const int anchor=lower?19:29;
        name(Name(a.id),(side?384-anchor:anchor)+dx,(lower?33:24)+dy,side!=0,100);
    }
    // combathud.png: reserve top edge x49..82, point x83..118,
    // both sloping one pixel left per row, y0..19. P2 mirrors P1.
    // Keep the native 48x32 pen raster and crop it to the brace; no scaling.
    static uint32_t portraitMix(uint32_t from,uint32_t to,unsigned value){
        const auto channel=[&](unsigned shift){
            const unsigned a=(from>>shift)&255u,b=(to>>shift)&255u;
            return (a*(100u-value)+b*value+50u)/100u;
        };
        return rgba(channel(0),channel(8),channel(16));
    }
    void portrait(unsigned side,const Actor& a,unsigned pointValue){
        const auto* face=faces_.Get(a.id);
        if(!face)return;
        // 0 = resting, 100 = point. Move the entire clipped portrait
        // and its brace together, not the underlying native fighter art.
        const int offset=int((34u*pointValue+50u)/100u);
        const int topX=49+offset;
        const int faceX=32+int((36u*pointValue+50u)/100u);
        const unsigned brightness=70u+(30u*pointValue+50u)/100u;
        const uint32_t purple=rgba(0x48,0x00,0x6c);
        const uint32_t accent=side?rgba(0x47,0x5a,0xff):rgba(0xff,0x00,0x00);
        const uint32_t bg=portraitMix(purple,accent,pointValue);
        const uint32_t brace=portraitMix(rgba(0xa0,0xa0,0xa0),0xffffffffu,pointValue);
        // The two slots share a diagonal two-pixel edge. Draw the incoming
        // frame last so that edge and its art always cover the outgoing one.
        for(int y=0;y<20;++y){
            const int left=topX-y;
            for(int i=0;i<36;++i){
                const int x=left+i;
                uint32_t color=bg;
                const bool edge=y==0||y==19||i<2||i>=34;
                if(edge)color=brace;
                else{
                    const int sx=x-faceX,sy=y+9;
                    if(sx>=0&&sx<xmvsf_hud_faces::Width&&sy<xmvsf_hud_faces::Height){
                        const uint32_t ink=faces_.Pixel(*face,a.id,a.nativeBank,a.matchSlot,
                            face->indices[sy*xmvsf_hud_faces::Width+sx]);
                        if(ink>>24)color=light(ink,brightness);
                    }
                }
                pixel(side?W-1-x:x,y,color);
            }
        }
    }
    void tagPortraits(unsigned side,const Team& t){
        if(!t.swap||frame_>=t.swap+10u){
            portrait(side,t.reserve,0);
            portrait(side,t.point,100);
            return;
        }
        // Match the bar transition's ten native frames. Smoothstep
        // moves the pair between their authored resting and point slots.
        const unsigned tick=unsigned(frame_-t.swap)+1u;
        const unsigned value=(tick*tick*(30u-2u*tick)+5u)/10u;
        portrait(side,t.reserve,100u-value); // outgoing, always underneath
        portrait(side,t.point,value);       // incoming, always on top
    }
    void tagBars(unsigned side,const Team& t){
        // Slot identities are swapped by the 68000. Animate old point and
        // reserve independently, then settle into the exact authored geometry.
        if(!t.swap||frame_>=t.swap+10){
            bar(side,t.point,false,0,0,0);bar(side,t.reserve,true,0,0,100);return;
        }
        const unsigned age=unsigned(frame_-t.swap);
        const int direction=side?-1:1;
        const bool first=age<5;
        const int n=first?int(age+1):int(10-age);
        // First half: outgoing point -9/-9, incoming reserve +10/+10.
        // Second half: use the new sizes, easing the offsets to zero.
        if(first){
            bar(side,t.reserve,false,-direction*9*n/5,-9*n/5,0);
            bar(side,t.point,true,direction*10*n/5,10*n/5,100);
        }else{
            bar(side,t.reserve,true,-direction*9*n/5,-9*n/5,100);
            bar(side,t.point,false,direction*10*n/5,10*n/5,0);
        }
    }
    void stun(unsigned side,const XM8733::Reading& reading){
        if(reading.total<=0)return;
        // Source art: Braces y40..47, Bars y42..45. P1's full
        // span is [88..152] on row 42, shrinking by one at BOTH
        // edges each row. P2 is its mirror; the sample is partial.
        const int x0=side?227:84,x1=side?300:157;
        for(int y=40;y<=47;++y)for(int x=x0;x<x1;++x)
            pixel(x,y,braces_.pixels[size_t(y)*W+x]);
        const int used=reading.flash?reading.total:std::clamp(reading.used,0,reading.total);
        const bool rainbow=used==reading.total;
        const int length=(65*used+reading.total-1)/reading.total;
        const uint32_t body=bars_.pixels[42*W+88];
        const uint32_t tip=bars_.pixels[42*W+152];
        for(int row=0;row<4;++row){
            const int span=std::max(0,length-2*row);
            for(int k=0;k<span;++k){
                const int x=88+row+k;
                const bool edge=k==span-1;
                uint32_t c=edge?tip:body;
                if(rainbow){
                    // Original diagonal hue pan, same 3px/native-frame
                    // motion and palette. The moving tip remains brighter.
                    c=XM8733::RainbowPan(static_cast<unsigned>(frame_),60-k,row);
                    if(edge){
                        const unsigned rr=c&255u,gg=(c>>8)&255u,bb=(c>>16)&255u;
                        c=rgba(rr+(255u-rr)/4u,gg+(255u-gg)/4u,bb+(255u-bb)/4u);
                    }
                }
                pixel(side?383-x:x,42+row,c);
            }
        }
        // Do not show uninitialized numbers during the round intro.
        if(!round_)return;
        char total[16];
        // Text.png's two examples are exactly the tinyfont glyphs:
        // P1 0/60 at x94..116, P2 0\\60 at x267..289, both y45..51.
        // A digit advances five pixels; the six-pixel slash has one
        // blank pixel on each side. Use the same SF2 ink palette as the character names.
        std::snprintf(total,sizeof(total),"%d%c%d",used,side?'\\':'/',reading.total);
        int totalWidth=0;
        for(const char* p=total;*p;++p){
            const auto g=TinyGlyph(static_cast<unsigned char>(*p));
            totalWidth+=g.w+((*p=='/'||*p=='\\')?2:0);
        }
        int x=(side?278:105)-totalWidth/2;
        for(const char* p=total;*p;++p){
            const auto g=TinyGlyph(static_cast<unsigned char>(*p));
            const bool slash=*p=='/'||*p=='\\';
            if(slash)++x;
            if(g.w)crop(tiny_,g,x,45);
            x+=g.w+(slash?1:0);
        }
        // No separate per-hit stun-damage number in gameplay.
    }
    // The chromatic cyan/magenta paint in the authored brace is the
    // gain mask. Preserve the original white border, gray brace and shadow.
    // Exact RGBA inks measured from HCMeter Brace.png. No neutral
    // pixels or transparent pixels can ever enter the gain effect.
    static constexpr bool hcFace(uint32_t c){
        return c==0xffff00ddu||c==0xffd5ff00u;
    }
    static constexpr bool hcShadow(uint32_t c){
        return c==0xffc300a9u||c==0xffa3c300u;
    }
    static constexpr bool hcMask(uint32_t c){return hcFace(c)||hcShadow(c);}
    static uint32_t hcBase(unsigned tier){
        const uint32_t colors[]={rgba(64,64,64),rgba(255,242,24),rgba(12,255,255),rgba(255,32,245)};
        return colors[std::min(tier,3u)];
    }
    bool loadHyperArt(){
        hcBrace_=xmvsf_home::LoadPng("combathud/layers/HCMeter Brace.png");
        hcDigits_[0]=xmvsf_home::LoadPng("combathud/layers/HCMeter0.png");
        for(unsigned n=1;n<=3;++n){
            const auto path="combathud/layers/HCMeter "+std::to_string(n)+".png";
            hcDigits_[n]=xmvsf_home::LoadPng(path.c_str());
        }
        if(!canvas(hcBrace_))return false;
        for(const auto& digit:hcDigits_)if(!canvas(digit))return false;
        hcFirst_.fill(W);hcLast_.fill(-1);
        for(int y=180;y<H;++y)for(int x=0;x<W;++x){
            if(!hcMask(hcBrace_.pixels[size_t(y)*W+x]))continue;
            const unsigned side=x>=W/2;
            const int distance=side?W-1-x:x;
            hcFirst_[side]=std::min(hcFirst_[side],distance);
            hcLast_[side]=std::max(hcLast_[side],distance);
        }
        if(hcLast_[0]<=hcFirst_[0]||hcLast_[1]<=hcFirst_[1])return false;
        // Cache nearest gain pixel for each neutral brace pixel, including
        // the diagonal metal and fine diagonal stripes at the inner end.
        // Only authored ink receives light: never tint transparent scenery.
        constexpr int radius=18;
        hcBounce_.assign(W*H,{});
        for(int y=180;y<H;++y)for(int x=0;x<W;++x){
            const size_t i=size_t(y)*W+x;
            const uint32_t c=hcBrace_.pixels[i];
            if(!(c>>24)||hcMask(c))continue;
            const unsigned r=c&255u,g=(c>>8)&255u,b=(c>>16)&255u;
            // Preserve white rims and bright neutral highlights verbatim.
            // Only actual gray metal can receive the smooth GI tint.
            if(r!=g||g!=b||r>=200u)continue;
            int nearest=-1,best=radius*radius+1;
            const int lo=x<W/2?0:W/2,hi=x<W/2?W/2:W;
            for(int yy=std::max(180,y-radius);yy<std::min(H,y+radius+1);++yy)
                for(int xx=std::max(lo,x-radius);xx<std::min(hi,x+radius+1);++xx){
                    const int dx=xx-x,dy=yy-y,dist=dx*dx+dy*dy;
                    if(dist>=best||dist>radius*radius)continue;
                    const int j=yy*W+xx;
                    if(hcFace(hcBrace_.pixels[size_t(j)])){nearest=j;best=dist;}
                }
            if(nearest>=0){
                // Spatial falloff is cached and time-invariant.
                constexpr unsigned strength=55u;
                const unsigned falloff=unsigned((radius*radius-best)*100/(radius*radius));
                hcBounce_[i]={nearest,strength*falloff/100u};
            }
        }
        return true;
    }
    static uint32_t hcInk(unsigned tier,int outward,int y,uint64_t frame,unsigned side,uint32_t mask){
        const uint32_t base=hcBase(tier);
        const uint32_t accent[]={hcBase(0),rgba(255,187,72),rgba(22,218,239),rgba(255,118,252)};
        const uint32_t core[]={hcBase(0),rgba(255,251,183),rgba(191,255,255),rgba(255,211,255)};
        // Shadow stays a solid, darker version of the gain color. No
        // speckle or pulse ever escapes the two bright face inks.
        if(hcShadow(mask))return light(base,76u);
        if(!tier)return base;
        // Move an ordered, one-pixel dot field through two octaves of
        // advected curl, like the menu's pixel dither, but emitting light
        // rather than cutting holes. Mirror the motion toward each edge.
        using Noise=xmvsf_home::FilmEdgeDither;
        const double t=double(frame%216000u)/60.0;
        const double advected=double(outward)-t*26.0;
        const double u=advected/15.0,v=(y-190)/5.0;
        const uint64_t seed=0xa4d782f1u+side*0x13ae91u;
        const auto curl=Noise::PotentialGradient(u,v,seed);
        const auto detail=Noise::PotentialGradient(u*1.8+curl.dy*0.55,v*1.5-curl.dx*0.55,seed^0x9e3779b9u);
        const double density=std::clamp(0.19+0.075*curl.dy+0.045*detail.dx,0.06,0.38);
        const int ix=int(std::floor(advected+curl.dy*2.0+detail.dy));
        const int iy=int(std::floor(double(y)-curl.dx*2.0-detail.dx));
        const double threshold=(Noise::kBayer8[size_t((iy&7)*8+(ix&7))]+0.5)/64.0;
        const uint32_t color=threshold<density*0.23?core[tier]:
                             threshold<density?accent[tier]:base;
        // Bright emissive base with a gentle overall pulse. Preserve
        // the darker authored gain-shadow pixels instead of bleaching them.
        const double pulse=1.01+0.11*std::sin(t*2.8);
        const unsigned inkValue=std::max({mask&255u,(mask>>8)&255u,(mask>>16)&255u});
        const double shade=pulse*double(inkValue)/255.0;
        const auto channel=[&](unsigned shift){return unsigned(std::clamp(double((color>>shift)&255u)*shade,0.0,255.0));};
        return (mask&0xff000000u)|channel(0)|(channel(8)<<8)|(channel(16)<<16);
    }
    void hyper(){
        if(!hcReady_)return;
        for(int y=180;y<H;++y)for(int x=0;x<W;++x){
            uint32_t c=hcBrace_.pixels[size_t(y)*W+x];
            const unsigned side=x>=W/2;
            if(hcMask(c)){
                const int distance=side?W-1-x:x;
                const unsigned tier=HyperTier(hcLevel_[side],hcGain_[side],distance,hcFirst_[side],hcLast_[side]);
                c=hcInk(tier,hcLast_[side]-distance,y,frame_,side,c);
            }
            pixel(x,y,c);
        }
        // Reflect only the stable tier color, not the animated emitter
        // pixels. This keeps the brace perfectly still and speckle-free.
        for(int y=180;y<H;++y)for(int x=0;x<W;++x){
            const size_t i=size_t(y)*W+x;
            const unsigned side=x>=W/2;
            const auto bounce=hcBounce_[i];
            if(bounce.emitter>=0&&bounce.weight){
                const int sx=bounce.emitter%W;
                const int distance=side?W-1-sx:sx;
                const unsigned tier=HyperTier(hcLevel_[side],hcGain_[side],distance,hcFirst_[side],hcLast_[side]);
                if(tier){
                    const uint32_t c=hcBrace_.pixels[i],emitter=hcBase(tier);
                    const unsigned value=c&255u;
                    const unsigned peak=std::max({emitter&255u,(emitter>>8)&255u,(emitter>>16)&255u});
                    const uint32_t reflected=rgba((emitter&255u)*value/peak,
                        ((emitter>>8)&255u)*value/peak,((emitter>>16)&255u)*value/peak);
                    // Colorization only: preserve the authored value,
                    // alpha and pixel coordinates, without pulse or noise.
                    pixel(x,y,(c&0xff000000u)|(portraitMix(c,reflected,bounce.weight)&0xffffffu));
                }
            }
            if(HyperDigitVisible(hcLevel_[side],hcGain_[side]))
                pixel(x,y,hcDigits_[hcLevel_[side]].pixels[i]);
        }
    }
    void timer(){
        const unsigned hp=std::min(teams_[0].point.hp,teams_[1].point.hp);
        const bool low=hp*100u<=144u*30u;
        const bool lost=(teams_[0].point.hp==0&&teams_[0].reserve.hp==0)||
                        (teams_[1].point.hp==0&&teams_[1].reserve.hp==0);
        const bool strobe=lost||hp*100u<=144u*5u;
        // Smooth triangular pulse above 5%; abrupt two-state flash below.
        const unsigned intensity=strobe?(pulsePhase_<32768u?0u:100u):
            (pulsePhase_<32768u?pulsePhase_:65535u-pulsePhase_)*100u/32768u;
        // KO lettering is embedded in TimerBox.png. Select only its
        // neutral white/gray ink; never recolor the blue frame or red box.
        for(int y=19;y<=48;++y)for(int x=160;x<=223;++x){
            uint32_t c=timerBox_.pixels[size_t(y)*W+x];
            if(!c)continue;
            const unsigned rr=c&255u,g=(c>>8)&255u,b=(c>>16)&255u;
            if(x>=181&&x<=202&&y>=20&&y<=32&&rr==g&&g==b&&rr>=180){
                if(low||lost){
                    // Minimum red value is 70% of source white, not 30%.
                    // Pulse toward the original bright white KO ink.
                    const unsigned red=rr*(70u+30u*intensity/100u)/100u;
                    const unsigned gb=rr*(30u+70u*intensity/100u)/100u;
                    c=rgba(red,gb,gb);
                }
            }
            pixel(x,y,c);
        }
        const auto& a=digits_[(clock_/10)%10];const auto& b=digits_[clock_%10];
        const int x=192-(a.w+b.w+2)/2;
        crop(timer_,a,x,35);crop(timer_,b,x+a.w+2,35);
    }
public:
    void LoadPortraits(const std::vector<uint8_t>& graphics,const std::vector<uint8_t>& program){faces_.Load(graphics,program);}
    bool Configure(bool enabled){
        if(!enabled){
            std::fprintf(stderr,"XMVSF COMBAT_HUD DISABLED by frontend or environment\n");
            return false;
        }
        bars_=xmvsf_home::LoadPng("combathud/Bars.png");braces_=xmvsf_home::LoadPng("combathud/Braces.png");
        timerBox_=xmvsf_home::LoadPng("combathud/TimerBox.png");examples_=xmvsf_home::LoadPng("combathud/Text.png");
        timer_=xmvsf_home::LoadPng("sf2timer.png");tiny_=xmvsf_home::LoadPng("tinyfont.png");
        points_.Load("sf2fontsmall.png",8);
        // Text.png is an authoring reference, not a required runtime layer.
        ready_=canvas(bars_)&&canvas(braces_)&&canvas(timerBox_)&&
            timer_.Valid()&&timer_.width==96&&timer_.height==12&&tiny_.Valid()&&tiny_.width==56&&tiny_.height==84&&points_.sheet.Valid();
        if(ready_){
            gradeTinyFont();
            // Timer sheet is proportional 1..9,0. Detect transparent gutters
            // rather than impose a uniform digit width.
            int start=-1,n=0;
            for(int x=0;x<=timer_.width;++x){
                bool ink=false;if(x<timer_.width)for(int y=0;y<timer_.height;++y)ink|=(timer_.pixels[size_t(y)*timer_.width+x]>>24)!=0;
                if(ink&&start<0)start=x;
                if(!ink&&start>=0){if(n<10)digits_[(n+1)%10]={start,0,x-start,12};++n;start=-1;}
            }
            ready_=n==10;
            if(ready_){
                overlay_.resize(W*H);
                hcReady_=loadHyperArt();
                std::fprintf(stderr,"XMVSF HYPER_HUD %s\n",hcReady_?"READY":"NATIVE FALLBACK");
                // Require the updated authored layers before replacing the
                // standalone meter; old artwork still has a safe fallback.
                stunArtReady_=(bars_.pixels[42*W+88]>>24)!=0 &&
                    (bars_.pixels[42*W+152]>>24)!=0 &&
                    bars_.pixels[42*W+88]!=bars_.pixels[42*W+152] &&
                    (braces_.pixels[40*W+84]>>24)!=0 &&
                    (braces_.pixels[40*W+299]>>24)!=0;
            }
        }
        std::fprintf(stderr,"XMVSF COMBAT_HUD %s source-art 384x224\n",ready_?"READY":"REFUSED");
        if(!ready_){
            std::fprintf(stderr,"XMVSF COMBAT_HUD assets Bars=%dx%d Braces=%dx%d TimerBox=%dx%d Text=%dx%d timer=%dx%d tiny=%dx%d points=%dx%d\n",
                bars_.width,bars_.height,braces_.width,braces_.height,timerBox_.width,timerBox_.height,
                examples_.width,examples_.height,timer_.width,timer_.height,tiny_.width,tiny_.height,
                points_.sheet.width,points_.sheet.height);
            for(const char* asset:{"combathud/Bars.png","combathud/Braces.png","combathud/TimerBox.png","sf2timer.png","tinyfont.png","sf2fontsmall.png"}){
                const auto path=xmvsf_home::FindAsset(asset);
                std::fprintf(stderr,"XMVSF COMBAT_HUD %s => %s\n",asset,path.empty()?"MISSING":path.c_str());
            }
        }
        return ready_;
    }
    bool Ready()const{return ready_;}
    bool HasStunArt()const{return ready_&&stunArtReady_;}
    bool HasHyperArt()const{return ready_&&hcReady_;}
    bool Active()const{return active_;}
    void SetMode(Mode mode){mode_=mode;wins_[0]=wins_[1]=0;Reset();}
    void Reset(){teams_[0]={};teams_[1]={};active_=round_=awarded_=false;frame_=0;clock_=99;pulsePhase_=0;trainingPoints_=0;hcLevel_={};hcGain_={};}
    void Observe(const std::vector<uint8_t>& r,uint64_t frame,bool allow,unsigned displayClock,unsigned trainingPoints,
                 const std::array<int,4>& matchPalette={{-1,-1,-1,-1}}){
        if(!ready_||!allow||r.size()<65536||r[0x5100]==0||word(r,0x5104)!=8){Reset();return;}
        if(active_&&frame<frame_)Reset();
        if(active_&&frame==frame_)return;
        const unsigned phase=r[0x5000];
        // A new Arcade match enters step 08 two frames before its stale
        // result state 12h clears. Never paint either HUD band over the
        // fully closed X-Men transition wall in those frames.
        if(!cps2recomp::xmvsf_vs::AuthoredHudPhase(phase)){Reset();return;}
        const uint64_t elapsed=active_?std::min<uint64_t>(frame-frame_,120u):1u;
        if(!active_)std::fprintf(stderr,"XMVSF COMBAT_HUD AUTHORED_ACTIVE frame=%llu phase=%u\n",
            static_cast<unsigned long long>(frame),phase);
        frame_=frame;active_=true;
        clock_=std::min(displayClock,99u);
        trainingPoints_=trainingPoints;
        joined_=r[0x5101];
        for(unsigned side=0;side<2;++side)arcadeScore_[side]=ArcadeScore(r,side);
        if(phase==6){round_=false;awarded_=false;}
        if(phase==8&&!round_){round_=true;awarded_=false;}
        for(unsigned side=0;side<2;++side){
            auto& t=teams_[side];auto p=Read(r,0x4000+side*0x400),q=Read(r,0x4800+side*0x400);
            // Native team-pick index follows tags. CPU never consults saved memory.
            if(joined_&(1u<<side)){
                p.matchSlot=matchPalette[side*2u+p.pick];
                q.matchSlot=matchPalette[side*2u+q.pick];
            }
            if(phase==6)t.swap=0;
            else if(t.seeded&&t.oldPick!=p.pick&&phase==8)t.swap=frame;
            t.point=p;t.reserve=q;t.oldPick=p.pick;t.seeded=true;
            // Shared native team gauge: byte +214, big-endian word +212.
            const unsigned base=0x4000+side*0x400;
            hcLevel_[side]=std::min(3u,unsigned(r[base+0x214]));
            hcGain_[side]=std::min(144u,word(r,base+0x212));
        }
        const unsigned hp=std::min(teams_[0].point.hp,teams_[1].point.hp);
        if(hp*100u<=144u*30u){
            // 54 frames at 30%, down to 16 at 5%. Phase is accumulated
            // continuously, so changing health does not jump the pulse.
            const unsigned period=hp<=7u?16u:16u+(std::min(hp,43u)-7u)*38u/36u;
            pulsePhase_=unsigned((pulsePhase_+elapsed*(65536u/period))&65535u);
        }else pulsePhase_=0;
        if(mode_==Mode::Versus&&round_&&!awarded_&&phase>=8){
            const bool l=teams_[0].point.hp==0&&teams_[0].reserve.hp==0;
            const bool rr=teams_[1].point.hp==0&&teams_[1].reserve.hp==0;
            if(l!=rr){++wins_[l?1:0];awarded_=true;}
        }
    }
    bool Paint(uint32_t* dst,size_t count,unsigned width,unsigned height,unsigned step,const cps2recomp::Video& video,const xmvsf_stun::Meter& meter,const uint8_t* occlusion){
        if(!active_||!dst||width<W||height!=H||count<size_t(width)*height||!step)return false;
        const unsigned inset=(width-W)/2;
        std::fill(overlay_.begin(),overlay_.end(),0u);
        for(unsigned side=0;side<2;++side)tagPortraits(side,teams_[side]);
        for(unsigned side=0;side<2;++side)tagBars(side,teams_[side]);
        if(HasStunArt()&&meter.Active())for(unsigned side=0;side<2;++side)stun(side,meter.Reading(side));
        timer();
        hyper();
        // Training points are awarded at the native damage hook. Arcade
        // scoring is still separate from the practice score.
        if(mode_==Mode::Versus){
            char label[32];for(unsigned side=0;side<2;++side){
                std::snprintf(label,sizeof(label),"%u WINS",wins_[side]);
                points_.Text(overlay_,W,H,label,side?206:178,10,1.f,255,side?0:2);
            }
        }else if(mode_==Mode::Training){
            char label[32];
            std::snprintf(label,sizeof(label),"%u",trainingPoints_);
            points_.Text(overlay_,W,H,label,178,10,1.f,255,2);
            points_.Text(overlay_,W,H,"TRAINING MODE",206,10,1.f,255,0);
        }else if(mode_==Mode::Arcade){
            for(unsigned side=0;side<2;++side){
                char score[24];
                const char* label=nullptr;
                if(joined_&(1u<<side)){
                    if(arcadeScore_[side]){
                        std::snprintf(score,sizeof(score),"%u",arcadeScore_[side]);
                        label=score;
                    }else label="NEW HERO";
                }else if((frame_/30u)%2u==0u)label="PRESS START";
                if(label)points_.Text(overlay_,W,H,label,side?206:178,10,1.f,255,side?0:2);
            }
        }
        video.PaintRecoverySparkles(overlay_.data(),sparkleCenters_);
        for(int y=0;y<H;++y){
            if(y>=60&&y<180)continue;
            for(int x=0;x<W;++x){
            const auto n=size_t(y)*W+x;uint32_t c=overlay_[n];
            if(!(c>>24)||(!XM87392::visible(x,y,step)&&!XM87392::shineCore(x,y,step)))continue;
            // The upper HUD retains its original actor/effect occlusion.
            // Hyper gauges are foreground UI, always above the fighters.
            if(y<60 && occlusion && width==W && occlusion[(y-cps2recomp::stun_depth::CaptureFirst)*W+x])continue;
            if(step<XM87392::RevealFrames){
                const uint32_t rgb=((c&255u)<<16)|(c&0xff00u)|((c>>16)&255u);
                const uint32_t glow=XM87392::shineRGB(rgb,x,y,step);
                c=(c&0xff000000u)|((glow&255u)<<16)|(glow&0xff00u)|((glow>>16)&255u);
            }
            xmvsf_home::Blend(dst[size_t(y)*width+inset+unsigned(x)],c);
        }
        }
        return true;
    }
};
}
