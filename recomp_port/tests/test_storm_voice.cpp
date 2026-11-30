#include "../../recomp/games/xmvsf/src/storm_voice.h"
#include <array>
#include <cassert>
#include <type_traits>
int main(){
    using namespace cps2recomp::xmvsf_voice;
    static_assert(std::is_trivially_copyable_v<Filter>);
    std::array<uint8_t,65536> ram{};
    auto word=[&](unsigned p,unsigned v){ram[p]=v>>8;ram[p+1]=v;};
    ram[0x5100]=1;ram[0x5000]=8;word(0x5104,8);
    word(0x4052,4);word(0x4040,0x22);word(0x4060,0x1802);word(0x4010,400);
    Filter f;
    f.Transform(ram.data(),1,true,0x58,0x8003); // bank for voice 12
    f.Transform(ram.data(),1,true,0x61,0x6508);
    assert(f.Transform(ram.data(),1,true,0x66,0x2000)==0);
    assert(f.Transform(ram.data(),1,true,0x56,0x2000)==0x2000);
    // Same sample on a different channel in a final one-on-one, no partner records.
    word(0x5104,10);ram[0x5113]=0;
    word(0x4052,0);word(0x4452,4);word(0x4440,0x22);
    word(0x4460,0x1404);word(0x4410,472);
    f.Transform(ram.data(),100,true,0x28,0x8003); // voice 6 bank
    f.Transform(ram.data(),100,true,0x31,0x6508);
    assert(f.Transform(ram.data(),100,true,0x36,0x2000)==0);
    f.Transform(ram.data(),100,true,0x28,0x8004);
    f.Transform(ram.data(),100,true,0x31,0x6508);
    assert(f.Transform(ram.data(),100,true,0x36,0x2000)==0x2000);
    // Other sample, original version and non-target action remain audible.
    f.Transform(ram.data(),100,true,0x61,0x7000);
    assert(f.Transform(ram.data(),100,true,0x66,0x2000)==0x2000);
    f.Transform(ram.data(),101,false,0x61,0x6508);
    assert(f.Transform(ram.data(),101,false,0x66,0x2000)==0x2000);
    word(0x4460,0x1004);
    f.Transform(ram.data(),130,true,0x61,0x6508);
    assert(f.Transform(ram.data(),130,true,0x66,0x2000)==0x2000);
}
