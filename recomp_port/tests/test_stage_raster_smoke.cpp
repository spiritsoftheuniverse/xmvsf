#include "../../recomp/port/xmvsf_stage_raster.h"
#include "../../recomp/port/xmvsf_honda_fx.h"
#include "../../recomp/port/xmvsf_blanka_stage.h"
#include <cassert>
#include <random>
using namespace port::xmvsf_home;
struct Image {
    int width=13,height=11;std::vector<uint32_t> pixels=std::vector<uint32_t>(width*height);
    bool Valid()const{return pixels.size()==size_t(width*height);}
};
static void reference(std::vector<uint32_t>& target,int width,int height,const Image& src,
                      StageRect crop,StageRect rect,int light,int opacity,bool flip){
    for(int y=std::max(0,rect.y);y<std::min(height,rect.y+rect.h);++y)
    for(int x=std::max(0,rect.x);x<std::min(width,rect.x+rect.w);++x){
        int sy=std::clamp(crop.y+int(int64_t(y-rect.y)*crop.h/rect.h),0,src.height-1);
        int dx=int(int64_t(x-rect.x)*crop.w/rect.w);
        int sx=std::clamp(crop.x+(flip?crop.w-1-dx:dx),0,src.width-1);
        uint32_t c=src.pixels[size_t(sy)*src.width+sx],&d=target[size_t(y)*width+x];
        int a=int(c>>24)*opacity/255;if(a<1)continue;
        uint32_t v=0xff000000u;
        for(unsigned shift:{0u,8u,16u}){
            const int s=int((c>>shift)&255u)*light/255,t=int((d>>shift)&255u);
            v|=uint32_t((t*(255-a)+s*a+127)/255)<<shift;
        }
        d=v;
    }
}
int main(){
    assert(blanka_fx::LayerX(1024,0)==-256);
    assert(blanka_fx::LayerX(1024,384)+1024==384);
    assert(blanka_fx::BottomPad==24&&blanka_fx::CameraMin==33);
    assert(blanka_fx::LayerY(471,33)==0);
    assert(blanka_fx::LayerY(471,-14)==0);
    assert(blanka_fx::LayerY(471,256)+407==184);
    assert(HondaObjectYShift(-14,blanka_fx::CameraMin)==-47);
    assert(blanka_fx::CloudSpeed(90)>blanka_fx::CloudSpeed(290));
    assert(blanka_fx::Pose({8,8},2,false)==0&&blanka_fx::Pose({8,8},2,true)==1);
    const auto curlA=blanka_fx::Curl(64,215,0),curlB=blanka_fx::Curl(1088,215,0);
    assert(std::abs(curlA.x-curlB.x)<1e-8&&std::abs(curlA.y-curlB.y)<1e-8);
    using namespace honda_fx;
    assert(WaterFrame(0)==0&&WaterFrame(8)==1&&WaterFrame(24)==3&&WaterFrame(48)==0);
    assert(FaceFrame(2,true)==1&&FaceFrame(2,false)==0);
    assert(SunColor(0xff554444u,0,true)!=SunColor(0xff554444u,3,true));
    assert(SunInk(0xff554444u)&&!SunInk(0xffeeeeeeu));
    std::array<uint8_t,65536> hr{};
    Clock hclock;
    hr[0x5000]=8;hr[0x4400]=1;hr[0x4611]=144;
    hclock.Observe(hr.data(),hr.size(),true,true,10);assert(!hclock.victory);
    hr[0x4611]=0;hclock.Observe(hr.data(),hr.size(),true,true,11);assert(hclock.victory);
    hr[0x4611]=144;hclock.Observe(hr.data(),hr.size(),true,true,12);
    hclock.Observe(hr.data(),hr.size(),true,true,101);assert(!hclock.victory);
    hr[0x4611]=0;hclock.Observe(hr.data(),hr.size(),true,true,102);assert(hclock.victory);
    hclock.Reset();hr[0x5000]=10;hr[0x5005]=1;
    hclock.Observe(hr.data(),hr.size(),true,false,200);assert(hclock.victory);
    hclock.Observe(hr.data(),hr.size(),false,false,201);assert(!hclock.victory);
    // Exact historical Wily camera registration, including the previously
    // frozen right corner and the missing left-world offset.
    assert(WilyCameraX(0)==-64&&WilyCameraX(384)==317);
    assert(WilyCameraX(-1)==-64&&WilyCameraX(385)==317);
    assert(WilyCameraX(317)<WilyCameraX(384));
    for(int x=1;x<=384;++x){
        const int delta=WilyCameraX(x)-WilyCameraX(x-1);
        assert(delta>=0&&delta<=1);
    }
    assert(RyuParallaxX(192,296,45)==0);
    assert(RyuParallaxX(192,0,45)==133);
    assert(RyuParallaxX(192,384,45)==-39);
    // Actual A2/B2 visible bounds; camera moves without pinning the moon.
    const auto left=AkumaMoonRect(768,471,0,256);
    const auto right=AkumaMoonRect(768,471,384,256);
    assert(left.x==-100&&right.x==-311&&left.y==-167);
    for(int x=0;x<=384;++x){
        const auto r=AkumaMoonRect(768,471,x,256);
        assert(r.x+466>=0&&r.x+303<384);
        assert(r.y+314>=0&&r.y+154<224);
    }
    assert(AkumaMoonRect(768,471,192,128).y==left.y+128);
    assert(AkumaMoonRect(768,471,192,256,6).y+148==
           AkumaMoonRect(768,471,192,256).y+154);
    // Sigma foreground retains native camera; rear never exposes an edge.
    assert(SigmaBackgroundRect(768,471,0,256).x==-106);
    assert(SigmaBackgroundRect(768,471,384,256).x==-278);
    for(int x=0;x<=384;++x)for(int y:{-14,128,256}){
        const auto r=SigmaBackgroundRect(768,471,x,y);
        assert(r.x<=0&&r.x+r.w>=384&&r.y<=0&&r.y+r.h>=224);
    }
    static_assert(SigmaPulse(0)==0&&SigmaPulse(240)==255&&SigmaPulse(480)==0);
    for(unsigned t=1;t<=480;++t)
        assert(std::abs(SigmaPulse(t)-SigmaPulse(t-1))<=3);
    const uint32_t orange=0xff2378dcu;
    const auto purple=SigmaGlowColor(orange,false),hot=SigmaGlowColor(orange,true);
    assert(((purple>>16)&255u)>((purple>>8)&255u));
    assert((hot&255u)>220u&&((hot>>8)&255u)>120u);
    for(uint32_t c:{0x002378dcu,0xff808080u,0xffdc7800u,0xff201008u}){
        assert(SigmaGlowColor(c,false)==c&&SigmaGlowColor(c,true)==c);
    }
    const uint32_t warmControl=0x801ec8dcu;
    const uint32_t coldSource=0x80c8d220u; // RGBA: 32,210,200,128
    const auto cold=SigmaColdGlow(coldSource,255);
    assert(SigmaColdGlow(coldSource,0)==coldSource);
    assert((cold>>24)==128u&&((cold>>16)&255u)>200u&&((cold>>8)&255u)<210u);
    for(uint32_t c:{warmControl,orange,0xff808080u,0xffdc7800u,0x00c8d220u,0xff302820u})
        assert(SigmaColdGlow(c,255)==c);
    Image cyanPixel;cyanPixel.width=cyanPixel.height=1;cyanPixel.pixels={coldSource};
    std::vector<uint32_t> coldTarget(1,0xff101010u),coldExpected=coldTarget;
    StageBlend(coldExpected[0],cold,255,255);
    StageBlit(coldTarget,1,1,cyanPixel,{0,0,1,1},{0,0,1,1},255,255,false,0,255);
    assert(coldTarget==coldExpected);
    // 60% art framing, with no rear canvas edge at any native camera.
    for(int x=0;x<=384;++x)for(int y:{-14,128,256}){
        const auto back=CaveLayerRect(x,y,12,20);
        assert(back.x<=0&&back.x+back.w>=384&&back.y<=0&&back.y+back.h>=224);
        const auto middle=CaveLayerRect(x,y,20,65);
        assert(middle.x<=0&&middle.x+middle.w>=384);
    }
    assert(CaveLayerRect(192,256,12,20).x==-38);
    assert(CaveLayerRect(192,256,12,20).y==-59);
    assert(CaveLayerRect(192,-14,12,20).y==-5);
    assert(CaveFloorSourceX(153)==0&&CaveFloorSourceX(613)==767);
    for(int x=0;x<768;++x)assert(CaveFloorSourceX(x)>=0&&CaveFloorSourceX(x)<768);
    assert(CaveFloorSourceX(0)<160&&CaveFloorSourceX(767)>607);
    assert(CaveNearest(282,283,471)==470);
    static_assert(CaveFade(0,120)==0&&CaveFade(60,120)==255&&CaveFade(120,120)==0);
    static_assert(CaveFade(0,360)==0&&CaveFade(180,360)==255&&CaveFade(360,360)==0);
    const uint32_t under=0xff302010u,aInk=0xff0000ffu,bInk=0xffff0000u;
    assert(CaveBlend(under,aInk,bInk,0)==aInk);
    assert(CaveBlend(under,aInk,bInk,255)==bInk);
    assert(CaveBlend(under,aInk,bInk,128)==0xff80007fu);
    const uint32_t halfAlpha=0x80abcdefu;
    assert(CaveBlend(under,halfAlpha,halfAlpha,0)==CaveBlend(under,halfAlpha,halfAlpha,128));
    assert(CaveBlend(under,0,0,128)==under);
    Image ca,cb;ca.width=cb.width=ca.height=cb.height=1;
    ca.pixels={aInk};cb.pixels={bInk};
    std::vector<uint32_t> cave(2,under);
    CavePairBlit(cave,2,1,ca,cb,{1,0,1,1},128);
    assert(cave[0]==under&&cave[1]==0xff80007fu);
    Image scaleA,scaleB;scaleA.width=scaleB.width=2;scaleA.height=scaleB.height=1;
    scaleA.pixels=scaleB.pixels={aInk,bInk};
    std::vector<uint32_t> wide(4,under);
    CavePairBlit(wide,4,1,scaleA,scaleB,{0,0,4,1},128);
    assert(wide[0]==aInk&&wide[1]==aInk&&wide[2]==bInk&&wide[3]==bInk);
    Image moon;moon.pixels.assign(size_t(moon.width*moon.height),0);
    moon.pixels[2*moon.width+4]=0x20000000;
    moon.pixels[8*moon.width+6]=0xff000000;
    assert(AkumaMoonCenterY2(moon)==10);
    // Nine-second hold, then a 70-second rainbow cycle, with no abrupt fade.
    static_assert(AkumaHueOffset(0)==0&&AkumaHueOffset(539)==0&&AkumaHueOffset(540)==0);
    static_assert(AkumaHueOffset(540+600)==219&&AkumaHueOffset(540+700)==256);
    static_assert(AkumaHueOffset(540+2100)==768&&AkumaHueOffset(540+4200)==0);
    static_assert(AkumaHueOffset(540+4200-1)==1535&&AkumaHueOffset(540+4200+600)==219);
    const uint32_t teal=0x80787800u;
    assert(AkumaShiftHue(teal,0)==teal);
    assert(AkumaShiftHue(teal,256)==0x80780000u);
    assert(AkumaShiftHue(teal,384)==0x8078003cu);
    assert(AkumaShiftHue(teal,768)==0x80000078u);
    assert(AkumaShiftHue(0x80777777u,768)==0x80777777u);
    assert(AkumaShiftHue(0x00787800u,384)==0x00787800u);
    for(unsigned t=1;t<=4740;++t){
        const int p=AkumaHueOffset(t),prev=AkumaHueOffset(t-1);
        assert((p-prev+1536)%1536<=1);
        const auto c=AkumaShiftHue(teal,p);
        assert((c>>24)==128u);
        const int r=int(c&255u),g=int((c>>8)&255u),b=int((c>>16)&255u);
        assert(std::max({r,g,b})==120&&std::min({r,g,b})==0);
    }
    Image tint;tint.width=2;tint.height=1;tint.pixels={0xff787800u,0x00787800u};
    for(int scaled:{2,4}){
        std::vector<uint32_t> target(scaled,0xff101010u);
        StageBlit(target,scaled,1,tint,{0,0,2,1},{0,0,scaled,1},255,255,false,768);
        for(int x=0;x<scaled;++x)assert(target[x]==(x<scaled/2?0xff000078u:0xff101010u));
        tint.pixels[0]=0xff0000ffu;
        StageBlit(target,scaled,1,tint,{0,0,2,1},{0,0,scaled,1});
        for(int x=0;x<scaled;++x)assert(target[x]==(x<scaled/2?0xff0000ffu:0xff101010u));
        tint.pixels[0]=0xff787800u;
    }
    // The 471px background covers the 224px screen plus 247px rise.
    // A full donor rise to -14 would otherwise expose 23px above it.
    assert(HondaMinCameraY(471,0,0,0)==9);
    assert(HondaDisplayY(-14,9)==9&&HondaObjectYShift(-14,9)==-23);
    assert(HondaDisplayY(256,9)==256&&HondaObjectYShift(256,9)==0);
    assert(HondaMinCameraY(471,12,3,2)==26);
    assert(HondaLayerRect(870,471,192,HondaDisplayY(-14,9),45,0).y==0);
    // Honda 870px art stays 1:1 and covers both native camera ends.
    const auto hl=HondaLayerRect(870,471,0,256,100,12);
    const auto hr=HondaLayerRect(870,471,384,256,100,12);
    const auto hc=HondaLayerRect(870,471,192,256,100,12);
    const auto bl=HondaLayerRect(870,471,0,256,45,12);
    const auto br=HondaLayerRect(870,471,384,256,45,12);
    assert(hl.x==-51&&hr.x==-435&&hc.x==-243);
    assert(hl.w==870&&hl.h==471&&hl.y==-235);
    assert(hl.x<=0&&hr.x+hr.w>=384&&bl.x-br.x<hl.x-hr.x);
    assert(HondaLayerRect(870,471,192,256,100,12,3,-4).x==hc.x+3);
    assert(HondaLayerRect(870,471,192,256,100,12,3,-4).y==hc.y-4);
    std::vector<uint8_t> ram(0x10000);
    auto word=[&](size_t i,int n){ram[i]=uint8_t(unsigned(n)>>8);ram[i+1]=uint8_t(n);};
    ram[0x5000]=8;ram[0x5113]=5;word(0x5104,8);word(0x524c,-64);word(0x5250,256);
    const auto a=StageCamera::Read(ram.data(),ram.size());
    word(0x524c,97);word(0x5250,53);
    const auto b=StageCamera::Read(ram.data(),ram.size());
    assert(a.active&&a.x==0&&a.y==256&&b.active&&b.x==161&&b.y==53);
    ram[0x5113]=4;assert(!StageCamera::Read(ram.data(),ram.size()).active);
    assert(!StageCamera::Read(nullptr,0).active);
    std::mt19937 rng(512);Image image;
    for(auto& c:image.pixels)c=rng();
    image.pixels[0]=0xff123456;image.pixels[1]=0x00123456;
    for(int i=0;i<1200;++i){
        StageRect crop{int(rng()%8)-3,int(rng()%8)-3,1+int(rng()%18),1+int(rng()%16)};
        StageRect dest{int(rng()%36)-18,int(rng()%28)-14,1+int(rng()%32),1+int(rng()%28)};
        if(i%3==0){crop={0,0,13,11};dest.w=13;dest.h=11;}
        const int light=i%2?255:int(rng()%256),opacity=i%4?255:int(rng()%256);const bool flip=i%5==0;
        std::vector<uint32_t> expected(32*24),actual;
        for(auto& c:expected)c=rng();actual=expected;
        reference(expected,32,24,image,crop,dest,light,opacity,flip);
        StageBlit(actual,32,24,image,crop,dest,light,opacity,flip);
        assert(actual==expected);
    }
}
