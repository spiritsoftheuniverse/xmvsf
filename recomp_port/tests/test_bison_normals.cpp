#include "../../recomp/games/xmvsf/src/bison_normals.h"
#include <array>
#include <cassert>
#include <cstdio>
using namespace cps2recomp::xmvsf_bison_normals;
int main(){
 for(unsigned side=0;side<2;++side){
  std::array<uint8_t,65536> mem{};auto* r=mem.data();
  unsigned p=actor(side),v=actor(side^1);
  sw(r,p,0x0101);sw(r,v,0x0101);sw(r,p+0x52,Bison);sw(r,v+0x52,0x1e);
  sw(r,p+0x254,472);sw(r,v+0x254,472);
  sw(r,p+0x10,472);sw(r,v+0x10,472);
  sw(r,p+0x60,0x1204);sw(r,p+0xa0,0x2800);
  r[p+0x64]=0x80;sw(r,p+0x70,0x18);sl(r,p+0x34,0xe55ec);
  sw(r,v+0x210,100);Frame f;f.before(r,true);
  sw(r,v+0x210,97);sw(r,v+6,0xc);r[v+0x85]=10;
  sl(r,v+0x88,0xff0000|p);sw(r,v+0x60,0x1c04);sw(r,v+0xe0,0x30);
  auto hit=mem;
  f.after(r);
  assert(w(r,v+0xe0)==0x230&&w(r,v+0xa4)==0x400);
  assert(w(r,v+0x210)==97&&w(r,v+0x10)==472&&w(r,v+0x60)==0x1c04);
  assert(l(r,v+0x14)==0&&l(r,v+0x20)==0x6000);
  assert(!verticalReaction(r,p,v,100)); // already transformed
  mem=hit;sw(r,p+0x70,0x48);sl(r,p+0x34,0xe55dc);
  auto first=mem;assert(!verticalReaction(r,p,v,100)&&mem==first);
  mem=hit;assert(!verticalReaction(r,p,v,97)&&mem==hit);
  sw(r,v+0xe0,0x630);auto dizzy=mem;assert(!verticalReaction(r,p,v,100)&&mem==dizzy);
  mem=hit;sw(r,v+6,0);auto blocked=mem;assert(!verticalReaction(r,p,v,100)&&mem==blocked);
  sw(r,p+0xa0,0x1c00);sw(r,p+0x60,0x20c);sw(r,p+0xaa,0x104);
  f.before(r,true);assert(r[p+0xab]==5&&r[p+0xaa]==1);
  f.after(r);assert(r[p+0xab]==4);
  sw(r,p+0xa0,0x281c);sw(r,p+0x60,0x1800);
  f.before(r,true);assert(r[p+0xab]==5);f.after(r);assert(r[p+0xab]==4);
  sw(r,p+0xa0,0x2806);f.before(r,true);assert(r[p+0xab]==4);f.after(r);
  sw(r,p+0xa0,0x1c00);f.before(r,false);assert(r[p+0xab]==4);f.after(r);
 }
 std::puts("Bison second HK and scoped SJ selector regression PASS");
}
