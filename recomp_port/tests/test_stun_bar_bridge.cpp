// Local standalone test, no ROM or SDL dependency.
#include "../../recomp/port/xmvsf_stun_bar.h"
#include <cassert>
#include <iostream>
int main() {
    using namespace port::xmvsf_stun;
    std::vector<uint8_t> program(kTable+38);
    for(unsigned i=0;i<19;++i) program[kTable+i*2+1]=i<18?XM8733::capacity[i]:60;
    Capacity c; assert(c.Load(program)); assert(c.Get(0)==50); assert(c.Get(0x24)==60);
    assert(!c.Get(0x25)); program[kTable+1]=51; assert(!c.Load(program)); program[kTable+1]=50;
    std::vector<uint8_t> art(61*6*4,255);
    XM8733::BarArt base{art.data(),61,6,61*4};
    Meter m; assert(m.Configure(program,base,true));
    std::vector<uint8_t> ram(0x10000);
    ram[0x5105]=8; ram[0x5000]=6;
    m.Observe(ram,1,true); assert(m.Active());
    std::vector<uint32_t> picture(kPixels,0x123456);
    assert(!m.Paint(picture.data(),picture.size(),384,224,0));
    assert(m.Paint(picture.data(),picture.size(),384,224,30));
    assert(picture[45*384+61]!=0x123456); assert(picture[0]==0x123456);
    using namespace cps2recomp::stun_depth;
    static_assert(!Object(4) && Object(5) && Object(6) && Object(7));
    // Scroll-only scenery is always a clear stencil, as below.
    std::vector<uint8_t> depth(Size,0u);
    depth[(45-First)*Width+61]=1;
    std::fill(picture.begin(),picture.end(),0x123456u);
    assert(m.Paint(picture.data(),picture.size(),384,224,30,depth.data()));
    assert(picture[45*384+61]==0x123456u); // foreground tree ink
    assert(picture[45*384+62]!=0x123456u); // transparent gap beside it
    std::fill(depth.begin(),depth.end(),1u);
    std::fill(picture.begin(),picture.end(),0x123456u);
    m.Paint(picture.data(),picture.size(),384,224,30,depth.data());
    for(auto px:picture) assert(px==0x123456u);
    ram[0x5000]=8; ram[0x4053]=0; ram[0x40B9]=50;
    ram[0x4453]=0x24; ram[0x44B9]=60;
    m.Observe(ram,2,true); assert(m.Reading(0).total==50); assert(m.Reading(1).total==60);
    ram[0x40B9]=43; m.Observe(ram,3,true);
    assert(m.Reading(0).used==7 && m.Reading(0).hitStun==7);
    m.Observe(ram,3,true); assert(m.Reading(0).hitStun==7);
    // A tag or a skipped native frame must not fabricate a per-hit value.
    ram[0x4053]=2; ram[0x40B9]=30; m.Observe(ram,4,true);
    assert(m.Reading(0).total==60 && !m.Reading(0).hitStun);
    ram[0x40B9]=2; m.Observe(ram,6,true); assert(!m.Reading(0).hitStun);
    ram[0x40B9]=60; ram[0x4135]=255; m.Observe(ram,7,true);
    assert(m.Reading(0).flash && !m.Reading(0).hitStun);
    m.Observe(ram,8,true); assert(m.Reading(0).flash);
    ram[0x5000]=0; m.Observe(ram,9,true); assert(!m.Active());
    assert(!m.Paint(picture.data(),picture.size(),384,224,30));
    std::cout<<"Native stun read-only bridge PASS\n";
}
