#include "../../recomp/port/xmvsf_stage_flash.h"
#include <cassert>
#include <array>
using namespace port::xmvsf_home::stagefx;
int main(){
    std::array<uint32_t,0xc00> palette{};
    for(unsigned i=0x400;i<0x800;++i)
        palette[i]=0x00102030u+((i%10)*0x000b0907u);
    const auto base=palette;
    Flash flash;
    assert(!NativeEffectMap(1,0x9080));
    assert(!NativeEffectMap(2,0x90c0));
    assert(!NativeEffectMap(3,0x9100));
    assert(NativeEffectMap(3,0x92c0));
    assert(DonorBrightness(170)==45);
    assert(DonorBrightness(117)==31);
    // Exact CPS2 floor division, from the actual F9 super capture.
    palette[0xbff]=117;
    assert(flash.Observe(palette.data(),0,8).Apply(0xffbb9988u)==0xff80695du);
    palette=base;
    assert(flash.Observe(palette.data(),1,8).Identity());
    palette[0x401]=0xffffffu;
    assert(flash.Observe(palette.data(),2,8).Identity());
    palette=base;
    const Effect bright{255,{68,68,68}};
    for(unsigned i=0x400;i<0x800;++i)palette[i]=bright.Apply(base[i]);
    const auto e=flash.Observe(palette.data(),3,8);
    assert(e.Apply(0x80706050u)==bright.Apply(0x80706050u));
    palette=base;palette[0xbff]=0xffffffu;
    assert(flash.Observe(palette.data(),4,8).Apply(0x80123456u)==0x80ffffffu);
    palette=base;
    assert(flash.Observe(palette.data(),5,8).Identity());
    for(unsigned i=0x400;i<0x800;++i)palette[i]=0xffffffu;
    assert(flash.Observe(palette.data(),6,8).Apply(0xff123456u)==0xffffffffu);
    palette=base;
    assert(flash.Observe(palette.data(),7,8).Identity());
    const Effect dim{127,{0,0,0}};
    for(unsigned i=0x400;i<0x800;++i)palette[i]=dim.Apply(base[i]);
    assert(!flash.Observe(palette.data(),8,8).Identity());
    flash.Reset();
    assert(flash.Observe(base.data(),9,8).Identity());
}
