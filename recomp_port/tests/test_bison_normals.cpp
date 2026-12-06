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
  // Pending hit velocity changes must be narrowly scoped and survive
  // HP=1 training. Real movement only occurs through the native reaction.
  mem=hit;sw(r,p+0x10,340);sw(r,v+0x10,360);
  sw(r,p+0x60,0x1a00);sw(r,p+0xa0,0x283c);
  sw(r,v+0x60,0x1c14);sw(r,v+0xe0,0x0210);
  sl(r,p+0x1c,0x00097000);sl(r,v+0xec,0xfffa6700);
  sl(r,v+0x1c,0x00035700);sl(r,v+0x20,0x6000);
  for(bool right:{false,true}){
   r[p+0x4b]=right?1:0;
   auto expected=mem;
   sw(expected.data(),v+0xac,0x0e00);
   sw(expected.data(),v+0xe0,0x0210);
   sw(expected.data(),v+0xe2,0x021a);
   sw(expected.data(),v+0xe4,0x020e);
   sw(expected.data(),v+0xe6,0);
   sl(expected.data(),v+0xe8,0);
   sl(expected.data(),v+0xec,0x0002ae00);
   assert(airReaction(r,p,v,0,true)&&mem==expected);
  }
  assert(l(r,v+0x1c)==0x00035700&&l(r,v+0x20)==0x6000);
  auto frozen=mem;assert(!airReaction(r,p,v,10)&&mem==frozen);
  // Ordinary LK while falling must retain the ordinary donor pop.
  assert(airReaction(r,p,v,0,false)&&l(r,v+0xe8)==0&&l(r,v+0xec)==0xfff8cd00);
  assert(w(r,v+0xac)==0x0e00&&w(r,v+0xe4)==0x050e);
  // Directional LK is selected by command even when rising.
  sl(r,p+0x1c,0xfff10000);
  assert(airReaction(r,p,v,0,true)&&l(r,v+0xe8)==0&&l(r,v+0xec)==0x0002ae00);
  assert(airReaction(r,p,v,0,false)&&l(r,v+0xec)==0xfff8cd00);
  // A down-forward LK edge during hitstop survives releasing Down.
  sw(r,p+0x60,0x1a02);
  LKCommand command;
  r[p+0x85]=4;
  command.sample(r,p,0x85);
  command.sample(r,p,0x80);
  command.sample(r,p,0);
  assert(command.queued&&command.queuedDown);
  r[p+0x85]=0;
  sw(r,p+0x60,0x1a00);command.observe(r,p);
  assert(command.active&&command.down);
  command.sample(r,p,0);assert(command.down);
  sw(r,p+0x60,0x1a02);command.observe(r,p);
  command.sample(r,p,0x80);
  sw(r,p+0x60,0x1a00);command.observe(r,p);
  assert(command.active&&!command.down);
  sw(r,p+0x60,0x1a02);sw(r,v+0x60,0x1c16);sw(r,v+0xe0,0x0220);
  sl(r,p+0x1c,0x000a0000);
  assert(airReaction(r,p,v,0)&&l(r,v+0xe8)==0&&l(r,v+0xec)==0xfff8cd00);
  assert(w(r,v+0xe0)==0x0220&&w(r,v+0xac)==0x1400&&w(r,v+0xe4)==0x0514&&w(r,v+0xe6)==0);
  sw(r,p+0x60,0x1802);sw(r,v+0xe0,0x0226);
  assert(airReaction(r,p,v,0)&&l(r,v+0xe8)==0&&l(r,v+0xec)==0xfff8cd00);
  assert(w(r,v+0xe0)==0x02a0&&w(r,v+0xac)==0x1400&&w(r,v+0xe4)==0x0514&&w(r,v+0xe6)==0x0600);
  sl(r,p+0x1c,0xfff10000);sw(r,v+0xe0,0x0226);
  assert(airReaction(r,p,v,0)&&l(r,v+0xec)==0xfff8cd00);
  sw(r,p+0x60,0x1804);auto heavy=mem;
  assert(!airReaction(r,p,v,0)&&mem==heavy);
  sw(r,p+0x60,0x1802);sw(r,v+0xe0,0x0630);auto stun=mem;
  assert(!airReaction(r,p,v,0)&&mem==stun);
  sw(r,v+0xe0,0x0226);sw(r,v+0x10,472);auto grounded=mem;
  assert(!airReaction(r,p,v,0)&&mem==grounded);
  sw(r,v+0x10,360);sl(r,v+0x88,0xff4800);auto other=mem;
  assert(!airReaction(r,p,v,0)&&mem==other);
  // Near-floor airborne MK contact remains tuned even on a native
  // overshoot frame (latest 9517 / 10100), not a standing normal.
  sl(r,v+0x88,0xff0000|p);sw(r,p+0x10,491);sw(r,p+0xaa,0x0204);
  sw(r,p+0x60,0x1a02);sw(r,p+0xa0,0x2828);sw(r,v+0xe0,0x0220);
  assert(airReaction(r,p,v,0)&&w(r,v+0xac)==0x1400);
  r[p+0xaa]=0;auto landed=mem;assert(!airReaction(r,p,v,0)&&mem==landed);
  // The active LK/MK record radius doubles, center and other axes
  // are untouched. Exact addresses match the engine's +6C table.
  sl(r,p+0x6c,kBisonBoxTable);sw(r,p+0x70,0x1f);r[p+0x82]=0x80;
  sw(r,p+0x60,0x1a00);
  assert(airBoxWord(r,kLKWidth,18)==36);
  assert(airBoxWord(r,kLKWidth-2,18)==18);
  assert(airBoxWord(r,kLKWidth+4,18)==18);
  assert(airBoxWord(r,kMKHeight,18)==18);
  sw(r,p+0x74,0x1f);assert(airBoxWord(r,kLKWidth,18)==18);sw(r,p+0x74,0);
  sw(r,p+0x70,0x20);sw(r,p+0x60,0x1a02);
  assert(airBoxWord(r,kMKHeight,12)==24);
  assert(airBoxWord(r,kMKHeight-4,12)==12);
  assert(airBoxWord(r,kMKHeight-2,12)==12);
  sw(r,p+0x52,0xe);assert(airBoxWord(r,kMKHeight,12)==12);sw(r,p+0x52,Bison);
  r[p+0x82]=0;assert(airBoxWord(r,kMKHeight,12)==12);
  // Synthetic ROM layout using the exact observed action roots.
  std::vector<uint8_t> rom(0x100000);auto* d=rom.data();
  constexpr unsigned tab=0xe5000,punch=0xe5800,kick=0xe5808,box=0x9e9a4;
  sl(d,0x08a918+Bison*2,tab);sw(d,tab+0x18,punch-tab);sw(d,tab+0x1a,kick-tab);
  const unsigned roots[]={0xe5908,0xe595c,0xe59c0,0xe5a14,0xe5a78,0xe5adc};
  for(int i=0;i<6;++i){
   unsigned sec=i<3?punch:kick,at=roots[i];
   sw(d,sec+2*(i%3),at-sec);sw(d,at+2,3);sw(d,at+4,0x28);sw(d,at+8,0x8000);sw(d,at+10,0x8000);
  }
  constexpr unsigned sj=0xe5174;
  // The native table offset is unsigned, so use a group before its frame.
  constexpr unsigned jumpSec=0xe5100;
  sw(d,tab+2,jumpSec-tab);sw(d,jumpSec+0xc,sj-jumpSec);
  sw(d,sj,0x0100);sw(d,sj+2,4);sw(d,sj+4,0x28);sw(d,sj+6,0x1276);
  sw(d,sj+8,0x8000);
  mem=hit;sl(r,p+0x68,box);
  Frame jumpFrame;jumpFrame.launcher[side]={true,false};
  uint16_t j1=side?0:8,j2=side?8:0;
  r[p+0x85]=4;
  jumpFrame.before(r,d,rom.size(),j1,j2,true);
  assert(w(r,p+0x60)==0x1204&&jumpFrame.launcher[side].up);
  r[p+0x85]=0;j1=j2=0;
  jumpFrame.before(r,d,rom.size(),j1,j2,true);
  assert(w(r,p+0x60)==0x020c&&w(r,p+0xa0)==0x1a28);
  assert(l(r,p+0x1c)==0xfff00000&&w(r,p+0x10)==472);
  assert(!jumpFrame.launcher[side].armed);
  sw(r,p+0x10,400);sw(r,p+0xaa,0x0104);sl(r,p+0x68,box);
  sw(r,p+0xa0,0x3c1c);sw(r,p+0x60,0x360c);sw(r,p+0x4e,12);
  sl(r,p+0x1c,0x00098000);sl(r,p+0x14,0x00050000);
  sw(r,p+0x84,0x8000);sw(r,p+0xf8,0x0200);sw(r,p+0xd0,0x0206);
  sw(r,p+0xcc,0x0304);sw(r,p+0xce,0x0200);
  assert(startNormal(r,p,d,rom.size(),3,true));
  assert(w(r,p+0x84)==0&&w(r,p+0xf8)==0x0100);
  assert(w(r,p+0xd0)==6&&w(r,p+0xcc)==4&&w(r,p+0xce)==0);
  assert(nativeNormalMask(0)==0x10&&nativeNormalMask(1)==0x20&&nativeNormalMask(2)==0x40);
  assert(nativeNormalMask(3)==0x100&&nativeNormalMask(4)==0x200&&nativeNormalMask(5)==0x400);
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
  assert(w(r,p+0xf8)==0x0100);
  // 7552: no input, stale MK queue must not reach the native CPU.
  sw(r,p+0xcc,0x0304);sw(r,p+0xce,0x0200);sw(r,p+0xd0,0);
  f.lanes[side].connected=true;
  p1=p2=0;
  f.before(r,d,rom.size(),p1,p2,true);
  assert(w(r,p+0x60)==0x1a00&&w(r,p+0xce)==0&&w(r,p+0xcc)==4);
  // A real MK edge before LK contact is queued, not discarded or
  // passed to the competing native chain recognizer.
  f.lanes[side].connected=false;
  p1=side?0:0x100;p2=side?0x100:0;
  f.before(r,d,rom.size(),p1,p2,true);
  assert(w(r,p+0x60)==0x1a00&&f.lanes[side].pending==16);
  assert((side?p2:p1)==0);
  f.lanes[side].connected=true;r[p+0x85]=3;
  p1=p2=0;f.before(r,d,rom.size(),p1,p2,true);
  assert(w(r,p+0x60)==0x1a00&&f.lanes[side].pending==16);
  r[p+0x85]=0;f.before(r,d,rom.size(),p1,p2,true);
  assert(w(r,p+0x60)==0x1a02&&w(r,p+0xf8)==0x0200);
  assert(f.lanes[side].pending==0);
 }
 std::puts("Bison native second HK and air cancel regression PASS");
}
