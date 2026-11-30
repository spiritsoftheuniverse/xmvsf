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
inline Controller resistance;
inline PopExit popExit;
inline bool Enabled(){return verified && FeatureOn("xmvsf_version4");}
inline bool Actor(const M68K &c){
 const auto b=c.a[6]&0xFFFFFFu;
 return b>=0xFF4000 && b<=0xFF4C00 && ((b-0xFF4000)%0x400)==0;
}
inline void ZeroFlags(M68K &c){c.flagC=false;c.flagV=false;c.flagN=false;c.flagZ=true;}
inline void Register(){
 hooksReady=local::ready && !HasHook(local::init) && !HasHook(local::air) &&
    !HasHook(local::hand) && !HasHook(local::ground);
 if(!hooksReady)return;
 AddHook(local::init,"V4DizzyInit",[](M68K& c){
  if(!Enabled() || !Actor(c))return false;
  c.Write(c.a[6]+0x83,0,0x80); c.Write(c.a[6]+0xF6,1,0);
  ZeroFlags(c);c.pc=local::init+12;Spend(c,32);return true;
 });
 AddHook(local::air,"V4DizzyAir",[](M68K& c){
  if(!Enabled() || !Actor(c))return false;
  // 87.95's five NOPs: retain existing flags, action, trajectory.
  c.pc=local::air+10;Spend(c,20);return true;
 });
 AddHook(local::hand,"V4DizzyNoStand",[](M68K& c){
  if(!Enabled() || !Actor(c))return false;
  c.Write(c.a[6]+0x135,0,0);ZeroFlags(c);
  c.pc=local::selector;Spend(c,28);return true;
 });
 AddHook(local::ground,"V4DizzyGroundRecovery",[](M68K& c){
  if(!Enabled() || !Actor(c))return false;
  // The original four JSRs and ADDQ at the landing site have already
  // executed. Finish the native combo exactly as in 87.99.
  Call(c,local::finalizer);
  c.Write(c.a[6]+0x134,0,0);ZeroFlags(c);
  c.pc=local::selector;Spend(c,48);return true;
 });
}
inline void Before(Machine &m){
 if(m.frame==0){
  resistance={};popExit={};
  verified=hooksReady && local::Verify(m.cpu.opcodes,m.cpu.romSize);
  // Recheck the live data table, including Alpha Chun-Li.
  const uint8_t *data=m.cpu.rom;
  if(!data || m.cpu.romSize<0x08BC6C+38)verified=false;
  if(verified)for(unsigned i=0;i<19;++i)
   if(data[0x08BC6C+i*2]!=0 || data[0x08BC6C+i*2+1]!=CAPACITY[i])verified=false;
  std::fprintf(stderr,"XMVSF V4 DIZZY %s init=%06X air=%06X hand=%06X ground=%06X selector=%06X finalizer=%06X\n",
   verified?"READY":"REFUSED (refresh or ROM signature)",local::init,local::air,local::hand,
   local::ground,local::selector,local::finalizer);
 }
 resistance.before(m.ram.data(),static_cast<unsigned>(m.frame),Enabled());
}
inline void After(Machine &m){
 const bool enabled=Enabled();
 resistance.after(m.ram.data(),static_cast<unsigned>(m.frame),enabled);
 popExit.After(m.ram.data(),enabled);
}
}
