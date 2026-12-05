#include "../../recomp/games/xmvsf/src/bison_normals.h"
#include <array>
#include <vector>
#include <cassert>
#include <cstdio>
using namespace cps2recomp::xmvsf_bison_normals;
int main(){
 for(unsigned side=0;side<2;++side){
  std::array<uint8_t,65536> mem{};auto* r=mem.data();
  unsigned p=actor(side),v=actor(side^1);
  sw(r,p,0x0101);sw(r,v,0x0101);r[p+3]=1;sw(r,p+0x52,Bison);sw(r,v+0x52,0x1e);
  sw(r,p+0x254,472);sw(r,v+0x254,472);sw(r,p+0x10,472);sw(r,v+0x10,472);
  sw(r,p+0x60,0x1204);sw(r,p+0xa0,0x2828);
  r[p+0x64]=0x80;sw(r,p+0x70,0x18);sl(r,p+0x34,0xe55ec);
  sw(r,v+0x210,1);sw(r,v+6,0xc);r[v+0x85]=10;
  sl(r,v+0x88,0xff0000|p);sw(r,v+0x60,0x1c04);sw(r,v+0xe0,0x30);
  const auto hit=mem;
  assert(verticalReaction(r,p,v,0));
  assert(w(r,v+0xe0)==0x230&&w(r,v+0xec)==0xfff4&&w(r,v+0x210)==1);
  assert(w(r,v+0x10)==472&&w(r,v+0x60)==0x1c04);
  assert(!verticalReaction(r,p,v,0));
  mem=hit;assert(!verticalReaction(r,p,v,10)&&mem==hit);
  sw(r,p+0x70,0x48);sl(r,p+0x34,0xe55dc);
  auto first=mem;assert(!verticalReaction(r,p,v,0)&&mem==first);
  mem=hit;sw(r,v+0xe0,0x630);auto dizzy=mem;assert(!verticalReaction(r,p,v,0)&&mem==dizzy);
  mem=hit;sw(r,v+6,0);auto blocked=mem;assert(!verticalReaction(r,p,v,0)&&mem==blocked);
  // Synthetic ROM layout using the exact observed action roots.
  std::vector<uint8_t> rom(0x100000);auto* d=rom.data();
  constexpr unsigned tab=0xe5000,punch=0xe5800,kick=0xe5808,box=0x9e9a4;
  sl(d,0x08a918+Bison*2,tab);sw(d,tab+0x18,punch-tab);sw(d,tab+0x1a,kick-tab);
  const unsigned roots[]={0xe5908,0xe595c,0xe59c0,0xe5a14,0xe5a78,0xe5adc};
  for(int i=0;i<6;++i){
   unsigned sec=i<3?punch:kick,at=roots[i];
   sw(d,sec+2*(i%3),at-sec);sw(d,at+2,3);sw(d,at+4,0x28);sw(d,at+8,0x8000);sw(d,at+10,0x8000);
  }
  sw(r,p+0x10,400);sw(r,p+0xaa,0x0104);sl(r,p+0x68,box);
  sw(r,p+0xa0,0x3c1c);sw(r,p+0x60,0x360c);sw(r,p+0x4e,12);
  sl(r,p+0x1c,0x00098000);sl(r,p+0x14,0x00050000);
  assert(startNormal(r,p,d,rom.size(),3,true));
  assert(w(r,p+0xa0)==0x283c&&w(r,p+0x60)==0x1a00);
  assert(l(r,p+0x1c)==0x00098000&&l(r,p+0x14)==0x00050000);
  sw(r,p+0xa0,0x281c);sw(r,p+0x60,0x1800);
  Frame f;f.lanes[side].observe(r,p);f.lanes[side].connected=true;
  uint16_t p1=side?0:0x80,p2=side?0x80:0;
  r[p+0x85]=3;
  f.before(r,d,rom.size(),p1,p2,true);assert(w(r,p+0x60)==0x1800);
  r[p+0x85]=0;p1=p2=0;
  f.before(r,d,rom.size(),p1,p2,true);assert(w(r,p+0x60)==0x1a00);
  assert(w(r,p+0xa0)==0x2828&&f.lanes[side].spent==(1u|8u));
 }
 std::puts("Bison native second HK and air cancel regression PASS");
}
