// Native 87.95/96/99 hook bridge. The generator resolves instruction
// sites from the local original ROM before translation. No opcode mutation.
#pragma once
#include "xmvsf.h"
#include "dizzy_state.h"
#include <cstring>
#if __has_include("xmvsf_dizzy_sites.h")
#include "xmvsf_dizzy_sites.h"
#else
namespace cps2recomp::xmvsf_dizzy::local {
inline constexpr bool ready=false;
inline constexpr uint32_t init=0,air=0,hand=0,ground=0,selector=0,finalizer=0;
inline bool Verify(const uint8_t*,std::size_t){return false;}
}
#endif

namespace cps2recomp::xmvsf_dizzy {
inline bool verified=false, hooksReady=false;
inline unsigned hookVisits[4]={};
inline int lastMode=-1;
inline unsigned traceFrame=0;
inline Controller resistance;
inline PopExit popExit;
inline bool Enabled(){return verified && FeatureOn("xmvsf_version4");}
inline bool Actor(const M68K &c){
 const auto b=c.a[6]&0xFFFFFFu;
 return b>=0xFF4000 && b<=0xFF4C00 && ((b-0xFF4000)%0x400)==0;
}
// Bounded per-site evidence even when the version/actor gate rejects a visit.
inline bool Enter(M68K &c,unsigned index,const char* name){
 const bool enabled=Enabled(), actor=Actor(c);
 if(std::getenv("XMVSF_DIZZY_TRACE") && hookVisits[index]++<24u){
  const auto b=c.a[6]&0xFFFFFFu;
  std::fprintf(stderr,"XMVSF DIZZY HOOK %s frame=%u pc=%06X actor=%06X verified=%u v4=%u accepted=%u",
   name,traceFrame,c.pc,b,unsigned(verified),unsigned(FeatureOn("xmvsf_version4")),unsigned(enabled&&actor));
  if(actor)std::fprintf(stderr," action=%04X flag=%02X resistance=%02X hitgate=%02X y=%u floor=%u sub=%04X",
    c.Read(b+0x60,1),c.Read(b+0x135,0),c.Read(b+0xB9,0),c.Read(b+0x83,0),
    c.Read(b+0x10,1),c.Read(b+0x254,1),c.Read(b+8,1));
  std::fprintf(stderr,"\n");std::fflush(stderr);
 }
 return enabled&&actor;
}
inline void ZeroFlags(M68K &c){c.flagC=false;c.flagV=false;c.flagN=false;c.flagZ=true;}
inline void Register(){
 hooksReady=local::ready && !HasHook(local::init) && !HasHook(local::air) &&
    !HasHook(local::hand) && !HasHook(local::ground);
 if(!hooksReady)return;
 AddHook(local::init,"V4DizzyInit",[](M68K& c){
  if(!Enter(c,0,"init"))return false;
  c.Write(c.a[6]+0x83,0,0x80); c.Write(c.a[6]+0xF6,1,0);
  ZeroFlags(c);c.pc=local::init+12;Spend(c,32);return true;
 });
 AddHook(local::air,"V4DizzyAir",[](M68K& c){
  if(!Enter(c,1,"air"))return false;
  // 87.95's five NOPs: retain existing flags, action, trajectory.
  c.pc=local::air+10;Spend(c,20);return true;
 });
 AddHook(local::hand,"V4DizzyNoStand",[](M68K& c){
  if(!Enter(c,2,"hand"))return false;
  c.Write(c.a[6]+0x135,0,0);ZeroFlags(c);
  c.pc=local::selector;Spend(c,28);return true;
 });
 AddHook(local::ground,"V4DizzyGroundRecovery",[](M68K& c){
  if(!Enter(c,3,"ground"))return false;
  // E804 is an RTS, reachable before actual floor contact. Never turn
  // a visit to this shared return into an early pop exit. Leave the
  // stock return and trajectory alone until the victim is on the floor.
  const auto b=c.a[6]&0xFFFFFFu;
  const unsigned y=c.Read(b+0x10,1),floor=c.Read(b+0x254,1);
  const unsigned action=c.Read(b+0x60,1),flag=c.Read(b+0x135,0);
  const bool grounded=floorValid(floor)&&y>=floor;
  const bool pop=dizzyPop(action)&&flag==0xffu;
  // A real airborne episode must have occurred before recovery. A
  // grounded initializer is not enough to end the newly started pop.
  bool seenAir=false;
  if(b==0xFF4000u||b==0xFF4400u){
   const unsigned p=(b-0xFF4000u)/0x400u,id=c.Read(b+0x52,1);
   const auto& prior=resistance.preFrame[p];
   if(cap(id)&&prior.valid&&prior.id==id&&prior.floor==floor){
    const auto& lock=resistance.victims[p][id>>1];
    seenAir=(prior.y<floor)||(lock.armed&&lock.seenAir&&traceFrame>lock.since);
   }
  }
  const bool recover=grounded&&pop&&seenAir;
  if(std::getenv("XMVSF_DIZZY_TRACE")&&(recover||hookVisits[3]<=24u))
   std::fprintf(stderr,"XMVSF DIZZY GROUND_%s frame=%u actor=%06X y=%u floor=%u action=%04X flag=%02X seenAir=%u\n",
    recover?"RECOVER":"DEFER",traceFrame,b,y,floor,action,flag,unsigned(seenAir));
  if(!recover)return false;
  // The original four JSRs and ADDQ retain their native execution.
  // At physical contact, finish the combo through the balanced entry.
  Call(c,local::finalizer);
  c.Write(c.a[6]+0x134,0,0);ZeroFlags(c);
  c.pc=local::selector;Spend(c,48);return true;
 });
}
inline void Before(Machine &m){
 traceFrame=static_cast<unsigned>(m.frame);
 if(m.frame==0){
  resistance={};popExit={};lastMode=-1;
  for(auto& n:hookVisits)n=0;
  const bool opcodeOK=local::ready && local::Verify(m.cpu.opcodes,m.cpu.romSize);
  verified=hooksReady && opcodeOK;
  // Recheck the live data table, including Alpha Chun-Li.
  const uint8_t *data=m.cpu.rom;
  bool capacityOK=data && m.cpu.romSize>=0x08BC6C+38;
  if(capacityOK)for(unsigned i=0;i<19;++i)
   if(data[0x08BC6C+i*2]!=0 || data[0x08BC6C+i*2+1]!=CAPACITY[i])capacityOK=false;
  verified=verified&&capacityOK;
  std::fprintf(stderr,"XMVSF DIZZY VERIFY map=%u registered=%u opcode=%u capacity=%u\n",
   unsigned(local::ready),unsigned(hooksReady),unsigned(opcodeOK),unsigned(capacityOK));
  std::fprintf(stderr,"XMVSF V4 DIZZY %s init=%06X air=%06X hand=%06X ground=%06X selector=%06X finalizer=%06X\n",
   verified?"READY":"REFUSED (refresh or ROM signature)",local::init,local::air,local::hand,
   local::ground,local::selector,local::finalizer);
 }
 const int mode=FeatureOn("xmvsf_version4")?1:0;
 if(mode!=lastMode){
  std::fprintf(stderr,"XMVSF DIZZY MODE frame=%u v4=%d active=%u\n",traceFrame,mode,unsigned(Enabled()));
  std::fflush(stderr);lastMode=mode;
 }
 resistance.before(m.ram.data(),static_cast<unsigned>(m.frame),Enabled());
}
inline void After(Machine &m){
 const bool enabled=Enabled();
 resistance.after(m.ram.data(),static_cast<unsigned>(m.frame),enabled);
 popExit.After(m.ram.data(),enabled);
}
}
