// Native stage-05 camera snapshot and exact nearest-neighbor CPU stage blitter.
// No SDL, guest writes, allocations or per-pixel coordinate division.
#pragma once
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace port::xmvsf_home {
struct StageCamera {
    int x=0,y=256;
    unsigned phase=0;
    bool active=false;
    static StageCamera Read(const uint8_t* ram,size_t size){
        StageCamera out;
        if(!ram||size<=0x5251u)return out;
        const auto word=[&](size_t at){
            const unsigned v=unsigned(ram[at])*256u+ram[at+1];
            return v&0x8000u?int(v)-65536:int(v);
        };
        out.phase=ram[0x5000];
        const int step=word(0x5104);
        out.active=ram[0x5113]==5u&&out.phase>=2u&&out.phase<=12u&&step>=5&&step<=8;
        if(out.active){out.x=word(0x524c)+64;out.y=word(0x5250);}
        return out;
    }
};
// Original FBNeo 86.49 painter: captured Wily artwork spans -64..317,
 // not the donor camera's 0..384. Map the entire native range, don't clamp
 // native X directly to the artwork bounds (which loses the right 67 pixels).
inline constexpr int WilyCameraX(int nativeX){
    return -64+(std::clamp(nativeX,0,384)*381+192)/384;
}
// Original 87.326 Ryu artwork registration: parallax uses RAW native X.
inline constexpr int RyuParallaxX(int layerX,int nativeX,int rate){
    return layerX-192-(nativeX-296)*rate/100;
}
struct StageRect {int x,y,w,h;};
// Honda uses authored CPS2-scale pixels, not a resize to the 768-wide
// collision envelope. Center the 870-wide art and keep the native floor.
inline constexpr StageRect HondaLayerRect(int w,int h,int cameraX,int cameraY,
                                           int rateX,int bottomPad,int dx=0,int dy=0){
    const int x=std::clamp(cameraX,0,384);
    const int y=std::clamp(cameraY,-14,256);
    return {(768-w)/2-192-(x-192)*rateX/100+dx,
            224-h+256-y+bottomPad+dy,w,h};
}
// Honda visible camera limit. Y decreases when the native camera rises.
inline constexpr int HondaMinCameraY(int height,int bottomPad,int layerY,int firstArtRow){
    return std::clamp(480-height+bottomPad+layerY+firstArtRow,-14,256);
}
inline constexpr int HondaDisplayY(int nativeY,int minimum){
    return std::max(std::clamp(nativeY,-14,256),std::clamp(minimum,-14,256));
}
inline constexpr int HondaObjectYShift(int nativeY,int minimum){
    return std::clamp(nativeY,-14,256)-HondaDisplayY(nativeY,minimum);
}
// The source composition is 768x471, but its original presentation was
// much too close in a 384x224 viewport. Keep authored pixels intact on disk;
// present the scenery at 60%, with the native floor camera unmodified.
inline constexpr int kCaveArtW=461,kCaveArtH=283;
inline constexpr StageRect CaveLayerRect(int cameraX,int cameraY,int rateX,int rateY){
    return {-(kCaveArtW-384)/2-(std::clamp(cameraX,0,384)-192)*rateX/100,
            224-kCaveArtH+(256-std::clamp(cameraY,-14,256))*rateY/100,
            kCaveArtW,kCaveArtH};
}
inline constexpr int CaveNearest(int position,int display,int source){
    return display<=1?0:(position*(source-1)+(display-1)/2)/(display-1);
}
// Reflect only the outer 84 scaled pixels when extending the ground.
// The center platform appears once, while the foreground continues to
// cover the entire native 768-pixel arena at both camera corners.
inline constexpr int CaveFloorSourceX(int worldX){
    constexpr int margin=(768-kCaveArtW)/2,band=84;
    int x=worldX-margin;
    const auto reflect=[](int distance){
        const int p=distance%(2*band);return p<=band?p:2*band-p;
    };
    if(x<0)x=reflect(-x);
    else if(x>=kCaveArtW)x=kCaveArtW-1-reflect(x-kCaveArtW+1);
    return CaveNearest(x,kCaveArtW,768);
}
inline constexpr int CaveFade(unsigned elapsed,unsigned period){
    const unsigned t=elapsed%period,half=period/2;
    const unsigned p=(t<=half?t:period-t)*255u/half;
    return int((p*p*(765u-2u*p)+32512u)/65025u);
}
// Blend A/B in premultiplied space directly onto the backdrop, not
// two successive translucent draws (which dim identical transparent art).
inline uint32_t CaveBlend(uint32_t dst,uint32_t a,uint32_t b,int fade){
    const unsigned wa=(a>>24)*unsigned(255-fade),wb=(b>>24)*unsigned(fade);
    const unsigned coverage=wa+wb;
    if(!coverage)return dst;
    if(a==b&&coverage==65025u)return a;
    const unsigned wd=65025u-coverage;
    uint32_t out=0xff000000u;
    for(unsigned shift:{0u,8u,16u}){
        const unsigned v=(((a>>shift)&255u)*wa+((b>>shift)&255u)*wb+
                         ((dst>>shift)&255u)*wd+32512u)/65025u;
        out|=v<<shift;
    }
    return out;
}
template<class Image>
inline void CavePairBlit(std::vector<uint32_t>& target,int width,int height,
                         const Image& a,const Image& b,StageRect rect,int fade){
    if(!a.Valid()||!b.Valid()||a.width!=b.width||a.height!=b.height||
       rect.w<=0||rect.h<=0||width<=0||width>384)return;
    const int x0=std::max(0,rect.x),x1=std::min(width,rect.x+rect.w);
    if(x0>=x1)return;
    std::array<int,384> columns{};
    for(int x=x0;x<x1;++x)
        columns[size_t(x-x0)]=CaveNearest(x-rect.x,rect.w,a.width);
    for(int y=std::max(0,rect.y);y<std::min(height,rect.y+rect.h);++y){
        const size_t start=size_t(CaveNearest(y-rect.y,rect.h,a.height))*a.width;
        for(int x=x0;x<x1;++x){
            const size_t src=start+size_t(columns[size_t(x-x0)]),dest=size_t(y)*width+x;
            target[dest]=CaveBlend(target[dest],a.pixels[src],b.pixels[src],fade);
        }
    }
}

// Sigma: rear art travels at 45% of the native foreground camera.
inline constexpr StageRect SigmaBackgroundRect(int w,int h,int cameraX,int cameraY){
    return {-(192+(std::clamp(cameraX,0,384)-192)*45/100),
            224-h+(256-std::clamp(cameraY,-14,256))*45/100,w,h};
}
// Preserve the original eight-second breathing period.  Smoothstep on
// each half-cycle gives soft purple -> hot orange -> purple transitions.
inline constexpr int SigmaPulse(unsigned elapsed){
    const unsigned t=elapsed%480u;
    const unsigned p=(t<=240u?t:480u-t)*255u/240u;
    return int((p*p*(765u-2u*p)+32512u)/65025u);
}
inline uint32_t SigmaGlowColor(uint32_t c,bool hot){
    if(!(c>>24))return c;
    const int r=int(c&255u),g=int((c>>8)&255u),b=int((c>>16)&255u);
    // Warm emitters only: avoid neutral machinery, cold colors and dark
    // outlines. Retain the authored variations in each glow's luminance.
    if(r<85||g<r/4||r<=b+8||g<b)return c;
    const int a=std::clamp(std::min({(r-85)*4,(r-b-8)*8,(g-b+4)*12}),0,255);
    if(!a)return c;
    const int v=std::min(255,r+32);
    const int rr=hot?std::min(255,r+48):v;
    const int gg=hot?std::min(255,g+42):std::min(255,g*3/5+12);
    const int bb=hot?std::min(255,b+12):std::max(b,v-8);
    const auto mix=[&](int s,int d){return uint32_t((s*(255-a)+d*a+127)/255);};
    return (c&0xff000000u)|mix(r,rr)|(mix(g,gg)<<8)|(mix(b,bb)<<16);
}

// Only bright, saturated cyan/teal emitters enter the cold pulse.
inline uint32_t SigmaColdGlow(uint32_t c,int pulse){
    if(pulse<=0||!(c>>24))return c;
    const int r=int(c&255u),g=int((c>>8)&255u),b=int((c>>16)&255u);
    const int hi=std::max(g,b),lo=std::min(g,b);
    if(hi<100||lo<hi*2/3||lo<=r+24)return c;
    const int mask=std::clamp(std::min((hi-100)*5,(lo-r-24)*8),0,255);
    const int a=mask*std::clamp(pulse,0,255)/255;
    if(!a)return c;
    const int rr=std::min(255,r+16),gg=g*3/5,bb=std::min(255,hi+55);
    const auto mix=[&](int s,int d){return uint32_t((s*(255-a)+d*a+127)/255);};
    return (c&0xff000000u)|mix(r,rr)|(mix(g,gg)<<8)|(mix(b,bb)<<16);
}

// Measured A2 alpha bounds x303..466, y154..314 in 768x471.
// Old +240 offset hides the disc at the grounded donor camera.
// Keep the native 55% X rate and Y motion, register the visible
// silhouette inside the open sky, not the transparent PNG canvas.
inline constexpr StageRect AkumaMoonRect(int w,int h,int cameraX,int cameraY,int alignY=0){
    return {(768-w)/2-std::clamp(cameraX,0,384)*55/100-100,
            224-h+256-std::clamp(cameraY,-14,256)+80+alignY,w,h};
}
template<class Image> inline int AkumaMoonCenterY2(const Image& a){
    int first=a.height,last=-1;
    for(int y=0;y<a.height;++y)for(int x=0;x<a.width;++x)
        if((a.pixels[size_t(y)*a.width+x]>>24)>=32u){
            first=std::min(first,y);last=std::max(last,y);
        }
    return last<0?a.height-1:first+last;
}

// Stage-entry clock, nominal 60 native frames/sec. After nine seconds,
// rotate continuously through seven color bands in seventy seconds.
inline constexpr unsigned kAkumaHoldFrames=9u*60u,kAkumaHueCycleFrames=70u*60u;
inline constexpr int AkumaHueOffset(unsigned elapsed){
    if(elapsed<=kAkumaHoldFrames)return 0;
    constexpr unsigned cycle=kAkumaHueCycleFrames;
    const unsigned t=(elapsed-kAkumaHoldFrames)%cycle;
    return int(uint64_t(t)*1536u/cycle);
}
// Packed RGBA: rotate the original teal artwork, without changing alpha,
// chroma, maximum channel value or any geometry.
inline uint32_t AkumaShiftHue(uint32_t c,int progress){
    if(progress<=0||(c>>24)==0)return c;
    const int r=int(c&255u),g=int((c>>8)&255u),b=int((c>>16)&255u);
    const int hi=std::max({r,g,b}),lo=std::min({r,g,b}),d=hi-lo;
    if(!d)return c;
    int hue=hi==r?256*(g-b)/d:hi==g?512+256*(b-r)/d:1024+256*(r-g)/d;
    hue=(hue+1536+progress)%1536;
    const int part=hue%256;
    const int up=lo+(d*part+128)/256,down=hi-(d*part+128)/256;
    int rr=0,gg=0,bb=0;
    switch(hue/256){
    case 0:rr=hi;gg=up;bb=lo;break;
    case 1:rr=down;gg=hi;bb=lo;break;
    case 2:rr=lo;gg=hi;bb=up;break;
    case 3:rr=lo;gg=down;bb=hi;break;
    case 4:rr=up;gg=lo;bb=hi;break;
    default:rr=hi;gg=lo;bb=down;break;
    }
    return (c&0xff000000u)|uint32_t(rr)|(uint32_t(gg)<<8)|(uint32_t(bb)<<16);
}

inline void StageBlend(uint32_t& dst,uint32_t src,int opacity,int light,int hue=0,int coldPulse=0){
    const int alpha=int(src>>24)*opacity/255;
    if(alpha<1)return;
    if(hue)src=AkumaShiftHue(src,hue);
    if(coldPulse)src=SigmaColdGlow(src,coldPulse);
    if(alpha==255&&light==255){dst=src;return;}
    const int inv=255-alpha;
    const int sr=int(src&255u)*light/255,sg=int((src>>8)&255u)*light/255,sb=int((src>>16)&255u)*light/255;
    const int r=(int(dst&255u)*inv+sr*alpha+127)/255;
    const int g=(int((dst>>8)&255u)*inv+sg*alpha+127)/255;
    const int b=(int((dst>>16)&255u)*inv+sb*alpha+127)/255;
    dst=0xff000000u|uint32_t(b)<<16|uint32_t(g)<<8|uint32_t(r);
}

template<class Image>
inline void StageBlit(std::vector<uint32_t>& target,int width,int height,const Image& source,
                      StageRect crop,StageRect rect,int brightness=255,int opacity=255,bool flip=false,int hue=0,int coldPulse=0){
    if(!source.Valid()||width<1||width>384||height<1||crop.w<=0||crop.h<=0||rect.w<=0||rect.h<=0||opacity<=0)return;
    const int x0=std::max(0,rect.x),y0=std::max(0,rect.y);
    const int x1=std::min(width,rect.x+rect.w),y1=std::min(height,rect.y+rect.h);
    if(x0>=x1||y0>=y1)return;
    const bool direct=!flip&&crop.w==rect.w&&crop.x+x0-rect.x>=0&&crop.x+x1-rect.x<=source.width;
    const bool directY=crop.h==rect.h&&crop.y+y0-rect.y>=0&&crop.y+y1-rect.y<=source.height;
    std::array<int,384> columns;
    if(!direct)for(int x=x0;x<x1;++x){
        const int sx=int(int64_t(x-rect.x)*crop.w/rect.w);
        columns[size_t(x-x0)]=std::clamp(crop.x+(flip?crop.w-1-sx:sx),0,source.width-1);
    }
    for(int y=y0;y<y1;++y){
        const int sy=directY?crop.y+y-rect.y:std::clamp(crop.y+int(int64_t(y-rect.y)*crop.h/rect.h),0,source.height-1);
        const auto* row=source.pixels.data()+size_t(sy)*source.width;
        auto* dst=target.data()+size_t(y)*width+x0;
        if(direct){
            const auto* src=row+crop.x+x0-rect.x;
            for(int x=0;x<x1-x0;++x)StageBlend(dst[x],src[x],opacity,brightness,hue,coldPulse);
        }else{
            for(int x=0;x<x1-x0;++x)StageBlend(dst[x],row[columns[size_t(x)]],opacity,brightness,hue,coldPulse);
        }
    }
}
}
