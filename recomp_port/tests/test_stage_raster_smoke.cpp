#include "../../recomp/port/xmvsf_stage_raster.h"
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
