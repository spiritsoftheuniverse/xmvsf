#include "../../recomp/games/xmvsf/src/dizzy_state.h"
#include <array>
#include <cassert>
#include <type_traits>
int main(){
 using namespace cps2recomp::xmvsf_dizzy;
 static_assert(std::is_trivially_copyable_v<Controller>);
 static_assert(std::is_trivially_copyable_v<PopExit>);
 std::array<uint8_t,65536> r{};
 auto w=[&](unsigned p,unsigned n){r[p]=n>>8;r[p+1]=n;};
 r[0x5000]=8;
 w(0x4052,0x24); w(0x4254,472); w(0x4010,472); r[0x40B9]=3;
 Controller c{}; PopExit x{};
 c.before(r.data(),1,true);
 w(0x4060,0x1C38); w(0x4010,430); r[0x4135]=255;r[0x40AA]=1;
 c.after(r.data(),1,true);x.After(r.data(),true);
 assert(c.victims[0][18].armed && r[0x40B9]==60);
 c.before(r.data(),2,true);w(0x4060,0x1C16);r[0x40B9]=40;
 c.after(r.data(),2,true);x.After(r.data(),true);
 assert(r[0x4135]==0 && r[0x40B9]==60 && c.victims[0][18].armed);
 c.before(r.data(),3,true);w(0x4010,472);r[0x40B9]=42;
 c.after(r.data(),3,true);assert(c.victims[0][18].armed);
 c.before(r.data(),4,true);w(0x4060,0);r[0x40AA]=0;r[0x40B9]=50;
 c.after(r.data(),4,true);assert(!c.victims[0][18].armed && r[0x40B9]==60);
 c.before(r.data(),5,true);r[0x40B9]=51;c.after(r.data(),5,true);
 assert(r[0x40B9]==51);
 auto original=r;c.before(r.data(),6,false);c.after(r.data(),6,false);x.After(r.data(),false);
 assert(r==original);
}
