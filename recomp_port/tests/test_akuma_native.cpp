#include "../../recomp/games/xmvsf/src/akuma_native.h"
#include <array>
#include <cassert>
#include <vector>
using namespace cps2recomp::xmvsf_akuma;
using namespace cps2recomp::xmvsf_akuma::XM87142;
static void W(uint8_t* r,unsigned p,unsigned v){r[p]=uint8_t(v>>8);r[p+1]=uint8_t(v);}
static void L(uint8_t* r,unsigned p,unsigned v){W(r,p,v>>16);W(r,p+2,v);}
int main(){
    std::vector<uint8_t> rom(0x100000);
    std::array<uint8_t,65536> ram{};
    auto* m=ram.data();auto* d=rom.data();
    constexpr unsigned offset=0x100, table=0xe0000, s2c=0xe1000, s2e=0xe2000;
    L(d,0x08a918+0x1e*2,table);
    W(d,table+0x2c,s2c-table);W(d,table+0x2e,s2e-table);
    auto root=[&](unsigned section,unsigned sel,unsigned ref,unsigned anim){
        W(d,section+sel,ref+offset-section);W(d,ref+offset+6,anim);
    };
    root(s2c,0x24,0xea8aa,0x59fa);root(s2c,0x26,0xea97e,0x59fa);
    root(s2c,0x28,0xeaa52,0x59fa);root(s2e,6,0xeb87a,0x59fa);
    root(s2e,2,0xeb692,0x67f8);
    W(d,0xeb372+offset+6,0x4fae);
    W(d,0xeb8ba+offset+6,0x64d4);W(d,0xeb8ba+offset+2,10);
    W(d,0xe9c9a+offset+6,0x661c);W(d,0xe9d16+offset+6,0x4c52);
    W(d,0xea96a+offset+6,0x59fa);W(d,0xe8242+offset+6,0x4fae);
    Mechanics mechanics;
    constexpr unsigned p=0x4000,q=0x4400;
    W(m,p,1);W(m,q,1);W(m,p+0x52,0x1e);W(m,q+0x52,0x12);
    m[0x5000]=8;W(m,p+0x254,300);W(m,q+0x254,300);W(m,p+0x10,300);
    // Version 2 must not write any RAM.
    const auto original=ram;mechanics.before(m,d,rom.size(),1,false);mechanics.after(m,d,rom.size(),1,false);assert(ram==original);
    assert(mechanics.prepare(d,rom.size(),true));assert(map().delta==offset);
    W(m,p+0x60,0x2c38);mechanics.after(m,d,rom.size(),2,true);
    W(m,p+0x60,0x2c3a);W(m,p+8,6);W(m,p+0xa0,0x2a28);
    L(m,p+0x34,0xeb372+offset);L(m,p+0x38,0xeb372+offset);
    W(m,p+0x42,0x4fae);W(m,p+0x3e,10);
    mechanics.after(m,d,rom.size(),3,true);assert(ramW(m,p+0x3e)==1);
    assert(ramW(m,p+0x60)==0x2c3a);
    // Native air super: verify relocated script, charge timing and intact action.
    W(m,p+0x60,0x2e06);W(m,p+8,2);m[p+0xd6]=0x0a;W(m,p+0x10,150);
    L(m,p+0x34,0xeb87a+offset);L(m,p+0x38,0xeb87a+offset+16);
    W(m,p+0x42,0x59fa);W(m,p+0x3e,10);
    mechanics.before(m,d,rom.size(),4,true);
    assert(ramL(m,p+0x34)==0xeb8ba+offset);assert(ramL(m,p+0x38)==0xeb8ca+offset);
    assert(ramW(m,p+0x3e)==2&&ramW(m,p+0x60)==0x2e06);
    // Original Tatsu hit edge and landing tail.
    W(m,p+0x60,0x2c40);W(m,p+0xa0,0x2a28);m[p+0xd6]=0x1c;
    L(m,p+0x34,0xe9c9a+offset);W(m,p+0x42,0x661c);W(m,p+0x70,0x4f);
    W(m,q+0x10,160);W(m,q+0x60,0x1c16);W(m,q+8,2);L(m,p+0x1c,8u<<16);
    L(m,q+0x1c,0);mechanics.after(m,d,rom.size(),5,true);
    L(m,q+0x1c,0xfff64a00);mechanics.after(m,d,rom.size(),6,true);
    assert(ramL(m,q+0x1c)>=5u*65536&&ramL(m,q+0x1c)<=11u*65536);
    W(m,p+0x60,0x2c46);W(m,p+8,4);W(m,p+0x10,300);W(m,p+0x42,0x4c52);
    L(m,p+0x34,0xe9d16+offset);W(m,p+0x3e,10);
    mechanics.after(m,d,rom.size(),7,true);assert(ramW(m,p+0x3e)==3);
    // Native forward jump -> LP air fireball -> native landing.
    mechanics.reset();W(m,p+0x60,0x0202);W(m,p+0xa0,0x0400);W(m,p+8,0);
    L(m,p+0x34,0xe8242+offset);W(m,p+0x42,0x4fae);W(m,p+0x10,300);
    L(m,p+0x14,0x3c000);L(m,p+0x1c,0xfff66000);
    mechanics.after(m,d,rom.size(),8,true);
    W(m,p+0xa0,0x0604);W(m,p+0x10,270);
    mechanics.after(m,d,rom.size(),9,true);
    W(m,p+0x60,0x2c24);W(m,p+0xa0,0x2a06);W(m,p+8,2);m[p+0xd6]=8;
    L(m,p+0x34,0xea8aa+offset);W(m,p+0x42,0x59fa);
    L(m,p+0x14,0x7800);L(m,p+0x1c,0xffff0000);
    mechanics.after(m,d,rom.size(),10,true);
    assert(ramL(m,p+0x14)==0x3ba00&&ramL(m,p+0x1c)==0xfff6cc00);
    W(m,p+0x10,300);L(m,p+0x1c,0x80000);
    mechanics.after(m,d,rom.size(),11,true);
    assert(ramL(m,p+0x34)==0xea96a+offset&&ramW(m,p+0x3e)==1);
    // A mismatched ROM refuses all writes rather than guessing addresses.
    std::vector<uint8_t> bad=rom;W(bad.data(),0xea8aa+offset+6,0);
    const auto snapshot=ram;
    mechanics.after(m,bad.data(),bad.size(),12,true);
    assert(!map().ready&&ram==snapshot);
    std::puts("XMVSF Akuma V4 relocated native mechanics smoke PASS");
}
