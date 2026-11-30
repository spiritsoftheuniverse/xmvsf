// Source-level regression for the FBNeo 87.121/219 guest-order port.
#include "../../recomp/games/xmvsf/src/cyclops_release.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace cps2recomp::xmvsf_cyclops;
static void run(unsigned side,unsigned floor,bool interrupt){
    std::array<uint8_t,65536> ram{};
    auto* r=ram.data();
    unsigned p=0x4000+side*0x400,other=0x4400-side*0x400;
    sb(r,0x5000,8);sw(r,p,0x0101);sw(r,p+0x40,0x21);sw(r,p+0x52,2);
    sw(r,p+0x254,floor);sw(r,p+0x10,floor-100);sw(r,p+0x0c,234);
    sw(r,p+0x60,0x0202);sb(r,p+0xa0,0x1c);sb(r,p+0xaa,1);
    sd(r,p+0x14,0x1234);sd(r,p+0x1c,0xffff4000);sd(r,p+0x34,0x123456);
    sw(r,p+0x210,144);sw(r,other+0x210,133);
    Tracker t;
    t.frame(1,r,true);
    sw(r,p+0x60,0x200c);sb(r,p+0xa0,0x32);t.frame(2,r,true);
    sw(r,p+0x60,0x200e);t.frame(3,r,true);
    assert(t.sides[side].waiting);
    for(unsigned f=4;f<=26;++f){
        t.frame(f,r,true);t.frame(f,r,true);
        assert(w(r,p+0x60)==0x200e);
    }
    if(interrupt){sw(r,p+0x60,0x1c16);sb(r,p+0xa0,0x0c);}
    t.frame(27,r,true);
    if(interrupt){assert(w(r,p+0x60)==0x1c16);assert(!t.sides[side].waiting);return;}
    assert(w(r,p+0x60)==0x0202);assert(d(r,p+0x14)==0);
    assert(d(r,p+0x1c)==0xffff4000&&d(r,p+0x34)==0x123456);
    assert(w(r,p+0x0c)==234&&w(r,p+0x10)==floor-100);
    assert(w(r,p+0x210)==144&&w(r,other+0x210)==133);
    assert(!t.sides[side].waiting);
    auto original=ram;t.frame(28,r,false);assert(ram==original);
}
int main(){
    run(0,472,false);run(1,865,false);run(0,472,true);
    std::puts("CYCLOPS RELEASE regression PASS");
}
