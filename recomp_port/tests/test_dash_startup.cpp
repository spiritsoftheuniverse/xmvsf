// Local regression for V4 forward/back/air dash startup only.
#include "../../recomp/games/xmvsf/src/dash_startup.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace cps2recomp::xmvsf_dash;
static void sl(uint8_t* r,unsigned p,uint32_t x){sw(r,p,x>>16);sw(r,p+2,x);}
static void run(unsigned side,unsigned mode,uint32_t velocity,bool enabled,bool offscreen,unsigned timer){
    std::array<uint8_t,65536> ram{};
    auto* r=ram.data();
    const unsigned p=0x4000+side*0x400,q=0x4400-side*0x400;
    r[0x5000]=8;sw(r,p,0x0101);sw(r,q,0x0101);sw(r,p+0x52,2);
    const uint32_t x=0x1000000u;
    sl(r,p+0xc,x);sl(r,q+0xc,offscreen?0x5000000u:0x1800000u);
    Controller c;
    c.frame(1,r,enabled);
    r[p+0xa0]=uint8_t(mode);sl(r,p+0x14,velocity);sw(r,p+0x3e,timer);
    const auto before=ram;
    c.frame(2,r,enabled);
    const bool patch=enabled&&!offscreen&&timerMayAdvance(timer);
    assert(w(r,p+0x3e)==(patch?1u:timer));
    auto expected=before;
    if(patch)sw(expected.data(),p+0x3e,1u);
    assert(ram==expected);
    // Once native motion starts, never shorten another held frame.
    sl(r,p+0xc,x+0x10000);sw(r,p+0x3e,7);
    c.frame(3,r,enabled);assert(w(r,p+0x3e)==7);
}
int main(){
    run(0,0x14,0,true,false,8);
    run(1,0x16,0,true,false,8);
    run(0,0x16,0xfff80000u,true,false,8);
    run(1,0x16,0x00080000u,true,false,8);
    run(0,0x3c,0x00080000u,true,false,8);
    run(0,0x14,0,false,false,8);
    run(0,0x14,0,true,true,8);
    run(1,0x16,0,true,false,0);
    run(1,0x16,0,true,false,0x7fff);
    std::puts("DASH STARTUP regression PASS");
}
