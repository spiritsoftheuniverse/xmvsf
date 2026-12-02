// Native recomp port of the FBNeo V4 Akuma mechanics (87.372/375/385/391).
// Recomp's RAM and data ROM are guest big-endian, NOT FBNeo word-swapped.
// All reference scripts are US addresses; verify relocation from the live
// European animation table (engine.cpp: 08A918) before using them.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <type_traits>
namespace cps2recomp::xmvsf_akuma {
namespace XM87142 {
inline unsigned ramB(const uint8_t* r,unsigned p){return r[p&65535u];}
inline unsigned ramW(const uint8_t* r,unsigned p){return (ramB(r,p)<<8)|ramB(r,p+1);}
inline unsigned ramL(const uint8_t* r,unsigned p){return (ramW(r,p)<<16)|ramW(r,p+2);}
inline unsigned rawW(const uint8_t* r,unsigned n,unsigned p){
    return r&&p<=n&&n-p>=2u?(unsigned(r[p])<<8)|r[p+1]:0;
}
inline unsigned rawL(const uint8_t* r,unsigned n,unsigned p){
    return r&&p<=n&&n-p>=4u?(rawW(r,n,p)<<16)|rawW(r,n,p+2):0;
}
struct Lookup{bool valid=false;unsigned script=0,animation=0;};
inline Lookup nativeRoot(const uint8_t* rom,unsigned n,unsigned fighter,unsigned action,unsigned selector){
    if(!rom||n<0x08A918u+fighter*2u+4u)return {};
    const unsigned table=rawL(rom,n,0x08A918u+fighter*2u);
    if(!table||table>=n||n-table<action+2u)return {};
    const unsigned off=rawW(rom,n,table+action);
    if(!off||off>=n-table)return {};
    const unsigned section=table+off;
    if(n-section<selector+2u)return {};
    const unsigned entry=rawW(rom,n,section+selector);
    if(!entry||entry>=n-section||n-section-entry<16u)return {};
    const unsigned script=section+entry;
    return {true,script,rawW(rom,n,script+6u)};
}
struct Mapping {
    const uint8_t* rom=nullptr;unsigned size=0;int64_t delta=0;
    bool checked=false,ready=false;
    void verify(const uint8_t* data,unsigned n){
        if(checked&&rom==data&&size==n)return;
        *this=Mapping{};checked=true;rom=data;size=n;
        struct Anchor{unsigned group,selector,reference,animation;};
        constexpr Anchor anchors[]={
            {0x2c,0x24,0x0ea8aa,0x59fa},{0x2c,0x26,0x0ea97e,0x59fa},
            {0x2c,0x28,0x0eaa52,0x59fa},{0x2e,0x06,0x0eb87a,0x59fa},
            {0x2e,0x02,0x0eb692,0x67f8}};
        bool ok=true,first=true;
        for(auto a:anchors){
            const auto root=nativeRoot(data,n,0x1e,a.group,a.selector);
            const int64_t d=int64_t(root.script)-a.reference;
            if(first){delta=d;first=false;}
            if(!root.valid||root.animation!=a.animation||d!=delta)ok=false;
            std::fprintf(stderr,"XMVSF AKUMA ROM anchor=%02X%02X native=%06X ref=%06X anim=%04X delta=%lld\n",
                a.group,a.selector,root.script,a.reference,root.animation,static_cast<long long>(d));
        }
        ready=ok;
        std::fprintf(stderr,"XMVSF AKUMA V4 ROM %s delta=%lld\n",ready?"READY":"REFUSED",static_cast<long long>(delta));
    }
};
inline Mapping& map(){static Mapping m;return m;}
inline unsigned nativeAddress(unsigned ref){
    const int64_t a=int64_t(ref)+map().delta;
    return a>=0&&a<=0xffffffffll?unsigned(a):~0u;
}
inline unsigned referenceAddress(unsigned native){
    const int64_t a=int64_t(native)-map().delta;
    return a>=0&&a<=0xffffffffll?unsigned(a):~0u;
}
inline unsigned scriptRef(const uint8_t* r,unsigned p){return referenceAddress(ramL(r,p));}
inline unsigned romW(const uint8_t* r,unsigned n,unsigned ref){return rawW(r,n,nativeAddress(ref));}
inline Lookup resolve(const uint8_t* r,unsigned n,unsigned id,unsigned action,unsigned selector){
    auto a=nativeRoot(r,n,id,action,selector);
    if(a.valid)a.script=referenceAddress(a.script);
    return a;
}
}

namespace XM87386AirArc {
static const std::int64_t GRAVITY=0x00006C00LL;
static const std::int64_t X_DRAG=0x00000600LL;
static const std::int64_t FIXED=0x00010000LL;
static inline bool enabled(){
 const char* v=std::getenv("XM87386_AKUMA_AIR_ARC");
 return !v || std::strcmp(v,"0")!=0;
}
static inline bool normalJumpAction(unsigned action){
 return action==0x0200u || action==0x0202u || action==0x0204u;
}
struct Fireball {
 unsigned action,first,last;
 Fireball(unsigned a=0u,unsigned f=0u,unsigned l=0u)
   :action(a),first(f),last(l){}
};
// The three original US ROM scripts have equal 13-record lengths.
// Do not alias MP/HP to the LP terminal or initial record.
static inline Fireball fireballFor(unsigned action){
 switch(action){
 case 0x2C24u:return {action,0x0EA8AAu,0x0EA96Au}; // LP
 case 0x2C26u:return {action,0x0EA97Eu,0x0EAA3Eu}; // MP
 case 0x2C28u:return {action,0x0EAA52u,0x0EAB12u}; // HP
 default:return {};
 }
}
static inline bool fireballAction(unsigned action){
 return fireballFor(action).action!=0u;
}
static inline bool nativeScript(const std::uint8_t* rom,unsigned size,
                                const Fireball& move,unsigned script){
 if(!move.action || !rom || size<move.last+16u ||
    script<move.first || script>move.last ||
    (script-move.first)%16u!=0u)return false;
 // All three source variants begin/end at native animation 59FA.
 return XM87142::romW(rom,size,move.first+6u)==0x59FAu &&
        XM87142::romW(rom,size,move.last+6u)==0x59FAu;
}
static inline bool dashJumpLaunch(unsigned action,unsigned mode,
                                  unsigned script,
                                  std::int64_t horizontalSpeed,
                                  std::int64_t vy){
 // These are distinct ORIGINAL jump launch modes after 0400/0402
 // dashes, not a generic high-speed normal or a superjump.
 // 0202/0414 is forward dash-jump: original F10 launch vx
 // +10.875/-12/-13.125, vy=-9.625 (16.16 fixed).
 if(action==0x0202u && mode==0x0414u)
  return script==0x0E8242u &&
         horizontalSpeed>=(8LL<<16) &&
         horizontalSpeed<=(14LL<<16) &&
         vy==-0x0009A000LL;
 // 0204/0416 is backward dash-jump: original F10 launch
 // vx +/-4.125, vy=-10.0. Do not inherit the dash's
 // preceding speed; use the actual jump's native VX.
 if(action==0x0204u && mode==0x0416u)
  return script==0x0E82D6u &&
         horizontalSpeed==0x00042000LL &&
         vy==-0x000A0000LL;
 return false;
}
static inline bool normalLaunch(unsigned action,unsigned mode,unsigned step,
                                unsigned y,unsigned floor,unsigned script,
                                unsigned anim,
                                std::int64_t vx,std::int64_t vy){
 // F10 87.389: original 0200/0202/0204 launch and exact native
 // 16.16 vertical velocity protect superjump and canceled attacks.
 // 0414/0416 are exceptional dash-jump takeoffs; qualify those
 // through native action/ROM script and launch speed separately.
 if(step!=0u || anim!=0x4FAEu || y+4u<floor || y>floor+4u)
  return false;
 const std::int64_t speed=vx<0?-vx:vx;
 if(mode==0x0414u || mode==0x0416u)
  return dashJumpLaunch(action,mode,script,speed,vy);
 if(mode!=0x0400u && mode!=0x0402u &&
    mode!=0x0408u && mode!=0x042Au)
  return false;
 switch(action){
 case 0x0200u:return script==0x0E81CEu &&
                speed==0 && vy==-0x00098000LL;
 case 0x0202u:return script==0x0E8242u &&
                speed==0x0003C000LL && vy==-0x0009A000LL;
 case 0x0204u:return script==0x0E82D6u &&
                speed==0x00042000LL && vy==-0x000A0000LL;
 default:return false;
 }
}
// Neutral UP after a dash uses action 0200, not the forward/back
// jump selectors 0202/0204. Allow only verified normal-jump modes
// (never superjump/cancel modes); 0412 is a candidate neutral launch.
static inline bool neutralDashMode(unsigned mode){
 return mode==0x0412u || mode==0x0414u || mode==0x0416u ||
        mode==0x0400u || mode==0x0402u || mode==0x0408u ||
        mode==0x042Au || mode==0x0604u;
}
static inline bool dashArcMode(unsigned action,unsigned mode){
 return (action==0x0200u && neutralDashMode(mode)) ||
        (action==0x0202u && mode==0x0414u) ||
        (action==0x0204u && mode==0x0416u);
}
// Recomp may observe a dash takeoff after the 68K has already moved
// the actor or advanced the launch controller. Resolve jump roots from
// the actual Europe ROM rather than assuming the special-move delta
// applies to the entire character animation table.
static inline bool observedDashLaunch(const uint8_t* rom,unsigned n,
        unsigned action,unsigned mode,unsigned step,unsigned y,unsigned floor,
        unsigned nativeScript,unsigned anim,std::int64_t vx,std::int64_t vy,
        bool fromGroundDash){
 const bool neutral=action==0x0200u,forward=action==0x0202u,backward=action==0x0204u;
 if(!neutral&&!forward&&!backward)return false;
 if(neutral){
  // No guessed ROM pointer and no promotion of an arbitrary airborne
  // neutral jump: require the immediately preceding native dash.
  if(!fromGroundDash || !neutralDashMode(mode))return false;
 }else{
  const unsigned launchMode=forward?0x0414u:0x0416u;
  if(mode!=launchMode && !(mode==0x0604u && fromGroundDash))return false;
 }
 if(step>4u || y>floor+4u || y+24u<floor ||
    vy< -0x000A4000LL || vy> -0x00080000LL)return false;
 const auto speed=vx<0?-vx:vx;
 if(neutral){
  // Preserve actual signed velocity, including zero for a vertical
  // takeoff. The neutral launch uses -9.5 native vertical velocity.
  if(speed>(14LL<<16) || vy< -0x00098000LL || vy> -0x00080000LL)return false;
 }else if(forward ? (speed<(8LL<<16)||speed>(14LL<<16))
                  : (speed<0x00038000LL||speed>0x00048000LL))return false;
 const auto root=XM87142::nativeRoot(rom,n,0x1eu,0x02u,action&0xffu);
 if(!root.valid || root.animation!=0x4faeu ||
    nativeScript<root.script || nativeScript-root.script>32u ||
    (nativeScript-root.script)%16u!=0u)return false;
 return XM87142::rawW(rom,n,nativeScript+6u)==anim;
}
static inline std::int64_t signedFixed(const std::uint8_t* ram,unsigned pos){
 const std::uint32_t raw=XM87142::ramL(ram,pos);
 return (raw&0x80000000u)?
        std::int64_t(raw)-0x100000000LL:std::int64_t(raw);
}
static inline void setFixed(std::uint8_t* ram,unsigned pos,
                            std::int64_t value){
 const std::uint32_t v=std::uint32_t(value);
 ram[(pos&65535u)]=std::uint8_t(v>>24u);
 ram[((pos+1u)&65535u)]=std::uint8_t(v>>16u);
 ram[((pos+2u)&65535u)]=std::uint8_t(v>>8u);
 ram[((pos+3u)&65535u)]=std::uint8_t(v);
}
static inline void setWord(std::uint8_t* ram,unsigned pos,unsigned value){
 ram[(pos&65535u)]=std::uint8_t(value>>8);
 ram[((pos+1u)&65535u)]=std::uint8_t(value);
}
static inline void setLong(std::uint8_t* ram,unsigned pos,unsigned value){
 setWord(ram,pos,value>>16u);
 setWord(ram,pos+2u,value);
}
static inline std::int64_t dragX(std::int64_t v){
 if(v>0)return v>X_DRAG?v-X_DRAG:0LL;
 if(v<0)return v< -X_DRAG?v+X_DRAG:0LL;
 return 0LL;
}
static inline void logEvent(unsigned frame,unsigned side,
                            const char* event,unsigned action,
                            unsigned y,unsigned floor,
                            std::int64_t nativeVx,std::int64_t nativeVy,
                            std::int64_t vx,std::int64_t vy){
 std::fprintf(stderr,
  "XM87.391 AKUMA_AIR_ARC_%s frame=%u side=%u action=%04X "
  "y=%u floor=%u velocity=%lld,%lld -> %lld,%lld\n",
  event,frame,side+1u,action,y,floor,
  (long long)nativeVx,(long long)nativeVy,
  (long long)vx,(long long)vy);
 const char* path=std::getenv("XM87386_AKUMA_AIR_ARC_LOG");
 if(!path||!*path)return;
 FILE* f=std::fopen(path,"ab");
 if(!f)return;
 std::fprintf(f,"%u\t%u\t%s\t%04X\t%u\t%u\t%lld\t%lld\t%lld\t%lld\n",
  frame,side+1u,event,action,y,floor,
  (long long)nativeVx,(long long)nativeVy,
  (long long)vx,(long long)vy);
 std::fclose(f);
}
// Native stage23 / 87.159 projectile-object ownership:
// P1 FF(E3D8 - slot*4), P2 FF(E3D8+150 - slot*4), 1..12.
// These are original 68K projectile actor links, not the body or
// sprite slots. An object can exist before its hitbox becomes active.
static inline bool hasObject(const unsigned* a,unsigned count,unsigned base){
 for(unsigned i=0u;i<count;++i)if(a[i]==base)return true;
 return false;
}
static inline unsigned linkedProjectiles(const std::uint8_t* ram,
                                         unsigned side,unsigned* objects){
 unsigned n=0u;
 for(unsigned slot=1u;slot<=12u;++slot){
  const unsigned address=0xE3D8u+side*0x150u-slot*4u;
  const unsigned base=XM87142::ramL(ram,address);
  if(base<0xFF5000u || base>0xFFFF00u)break;
  if(!hasObject(objects,n,base))objects[n++]=base;
 }
 return n;
}
static inline bool limitMultipleAirProjectiles(){
 const char* v=std::getenv("XM87391_AKUMA_PROJECTILE_HOVER");
 return !v || std::strcmp(v,"0")!=0;
}
static inline void projectileNote(unsigned frame,unsigned side,
                                  const char* event,unsigned action,
                                  unsigned object,unsigned count){
 std::fprintf(stderr,
  "XM87.391 AKUMA_PROJECTILE_%s frame=%u side=P%u action=%04X "
  "object=%06X tracked=%u\n",
  event,frame,side+1u,action,object,count);
 const char* path=std::getenv("XM87391_AKUMA_PROJECTILE_LOG");
 if(!path||!*path)return;
 FILE* f=std::fopen(path,"ab");
 if(!f)return;
 std::fprintf(f,"%u\t%u\t%s\t%04X\t%06X\t%u\n",
     frame,side+1u,event,action,object,count);
 std::fclose(f);
}
struct Side {
 unsigned lastFrame=~0u,lastAction=~0u,lastMode=0u,lastId=~0u;
 unsigned lastY=~0u,landingFrame=~0u;
 std::int64_t lastJumpVX=0,lastJumpVY=0;
 std::int64_t arcVX=0,arcVY=0;
 bool ordinaryJump=false,arcActive=false,dashJump=false;
 bool landingArmed=false,landingWaitReported=false;
 // Persistent only for this active Akuma. A tagged projectile must
 // have joined the native owner list during his air-fireball action.
 unsigned priorLinks[12]={},priorCount=0u;
 unsigned airFireballs[12]={},airFireballCount=0u;
 bool existingProjectileHover=false;
};
struct State {
 Side side[2];
 void reset(){side[0]=Side{};side[1]=Side{};}
 void afterCpu(std::uint8_t* ram,const std::uint8_t* rom,
               unsigned romSize,unsigned frame,const char* driver,
               bool version4,bool runahead){
  if(!version4||runahead||!enabled()||!ram||!rom||!driver||
     !XM87142::map().ready ||
     XM87142::ramB(ram,0x5000u)!=8u){
   reset();return;
  }
  // Source US ROM is validated separately for LP, MP and HP.
  // The caller is symmetrical for 4000 (P1) and 4400 (P2).
  if(romSize<0x0EAB22u){reset();return;}
  for(unsigned i=0u;i<2u;++i){
   Side& s=side[i];
   if(s.lastFrame==frame)continue;
   if(s.lastFrame!=~0u &&
      (frame<s.lastFrame || frame-s.lastFrame>1u))s=Side{};
   const unsigned p=0x4000u+i*0x400u;
   const unsigned id=XM87142::ramW(ram,p+0x52u);
   const unsigned action=XM87142::ramW(ram,p+0x60u);
   const unsigned mode=XM87142::ramW(ram,p+0xA0u);
   const unsigned step=XM87142::ramW(ram,p+0x08u);
   const unsigned script=XM87142::scriptRef(ram,p+0x34u);
   const unsigned anim=XM87142::ramW(ram,p+0x42u);
   const unsigned d6=XM87142::ramB(ram,p+0xD6u);
   const unsigned y=XM87142::ramW(ram,p+0x10u);
   const unsigned floor=XM87142::ramW(ram,p+0x254u);
   const std::int64_t nativeVX=signedFixed(ram,p+0x14u);
   const std::int64_t nativeVY=signedFixed(ram,p+0x1Cu);
   const bool actor=id==0x001Eu && floor>=32u && floor<2048u;
   // Retire already-fired projectile objects as soon as the ROM
   // removes their link (even if their old RAM slot is reused).
   // Do this BEFORE deciding the NEXT cast's hover state.
   unsigned currentLinks[12]={};
   const unsigned currentCount=linkedProjectiles(ram,i,currentLinks);
   if(!actor){
    s.airFireballCount=0u;s.existingProjectileHover=false;
   }else{
    for(unsigned j=0u;j<s.airFireballCount;){
     const unsigned object=s.airFireballs[j];
     if(!hasObject(currentLinks,currentCount,object)){
      for(unsigned k=j+1u;k<s.airFireballCount;++k)
       s.airFireballs[k-1u]=s.airFireballs[k];
      s.airFireballs[--s.airFireballCount]=0u;
      projectileNote(frame,i,"EXPIRED",action,object,s.airFireballCount);
     }else ++j;
    }
   }
   const bool jump=actor && normalJumpAction(action);
   const Fireball move=fireballFor(action);
   // Entry evidence for either fighter slot, even if the subsequent
   // ROM-script or jump-history qualification rejects this move.
   // Ensures P2 and MP/HP failures never disappear from the log.
   if(actor && move.action!=0u &&
      (s.lastAction!=action || s.lastId!=id))
    logEvent(frame,i,"FIREBALL_ENTRY",action,y,floor,
             nativeVX,nativeVY,s.lastJumpVX,s.lastJumpVY);
   const bool fireballPose=actor && move.action!=0u &&
       mode==0x2A06u && d6==8u && step>=2u &&
       nativeScript(rom,romSize,move,script);
   const bool fireball=fireballPose && y<floor;
   // A dash reversal can advance the native mode before we sample it.
   // Use the actual consecutive dash action as provenance; the jump
   // itself still must pass the ROM root, animation, velocity and Y gates.
   const bool priorDash=s.lastId==id && (s.lastAction==0x0400u || s.lastAction==0x0402u) &&
       s.lastFrame!=~0u && s.lastFrame+1u==frame;
   const bool observedDash=jump && observedDashLaunch(rom,romSize,action,mode,step,y,floor,
       XM87142::ramL(ram,p+0x34u),anim,nativeVX,nativeVY,priorDash);
   const bool launch=jump && XM87142::romW(rom,romSize,script+6u)==anim && normalLaunch(action,mode,step,y,floor,
                                           script,anim,nativeVX,nativeVY);
   if(jump && priorDash && !launch && !observedDash){
    const auto root=XM87142::nativeRoot(rom,romSize,0x1eu,0x02u,action&0xffu);
    std::fprintf(stderr,
        "XMVSF AKUMA_DASH_GATE frame=%u side=%u prev=%04X/%04X action=%04X mode=%04X step=%u "
        "script=%06X root=%06X anim=%04X y=%u floor=%u vx=%lld vy=%lld\n",
        frame,i+1u,s.lastAction,s.lastMode,action,mode,step,
        XM87142::ramL(ram,p+0x34u),root.script,anim,y,floor,
        static_cast<long long>(nativeVX),static_cast<long long>(nativeVY));
   }
   if((launch||observedDash) && !s.ordinaryJump){
    s.ordinaryJump=true;
    s.dashJump=observedDash || mode==0x0414u || mode==0x0416u;
    if(s.dashJump){
     // A fast cast may cancel directly from 0414/0416; the launch
     // already contains the real signed native jump velocity.
     s.lastJumpVX=nativeVX;s.lastJumpVY=nativeVY;
     logEvent(frame,i,"DASH_JUMP_LAUNCH",action,y,floor,
              nativeVX,nativeVY,nativeVX,nativeVY);
    }
   }
   // Native Y has reached the EXACT fighter floor while action is
   // still 2C24/2C26/2C28 / mode 2A06. Native movement clamps Y
   // but animation continues for 2-16f. That is floor contact, not
   // the guest's landing-action transition.
   const bool floorContact=fireballPose && y>=floor &&
       nativeVY>=0 && s.lastId==id && s.lastAction==action &&
       s.lastMode==0x2A06u && s.lastY<floor &&
       s.lastFrame!=~0u && s.lastFrame+1u==frame;
   if(s.landingArmed){
    if(!fireballPose || id!=s.lastId){
     logEvent(frame,i,"LAND_NATIVE_EXIT",action,y,floor,
              nativeVX,nativeVY,nativeVX,nativeVY);
     s.landingArmed=false;
    }else if(!s.landingWaitReported &&
             frame>=s.landingFrame+3u){
     logEvent(frame,i,"LAND_PENDING",action,y,floor,
              nativeVX,nativeVY,nativeVX,nativeVY);
     s.landingWaitReported=true;
    }
   }
   if(floorContact && !s.landingArmed){
    // Native 68000 script runner: finish the CURRENT strength's
    // original terminal 16-byte record, then let ROM choose its own
    // landing step. 0 is the sentinel; use one positive frame.
    setLong(ram,p+0x34u,XM87142::nativeAddress(move.last));
    setLong(ram,p+0x38u,XM87142::nativeAddress(move.first));
    setWord(ram,p+0x3Eu,1u);
    setWord(ram,p+0x42u,0x59FAu);
    s.landingArmed=true;s.landingWaitReported=false;
    s.landingFrame=frame;
    s.arcActive=false;s.ordinaryJump=false;s.dashJump=false;
    logEvent(frame,i,"LAND_SCRIPT_FINISH",action,y,floor,
             nativeVX,nativeVY,nativeVX,nativeVY);
   }
   if(s.arcActive && !fireball){
    logEvent(frame,i,"END",action,y,floor,nativeVX,nativeVY,
             s.arcVX,s.arcVY);
    s.arcActive=false;
   }
   // Snapshot whether an OLD Akuma fireball is still on screen.
   // Do this before registering objects spawned by the current cast.
   // Different LP/MP/HP actions can also chain directly into another
   // cast, so compare actions rather than only the 2Cxx family.
   const bool atFireballEntry=fireball &&
        (s.lastAction!=action || s.lastId!=id);
   if(atFireballEntry){
    s.existingProjectileHover=limitMultipleAirProjectiles() &&
                              s.airFireballCount!=0u;
    projectileNote(frame,i,
        s.existingProjectileHover?"EXISTING_HOVER":"CLEAR_ARC",
        action,0u,s.airFireballCount);
    // A direct LP->MP/HP recast must not inherit the previous
    // cast's moving arc while its first projectile remains alive.
    if(s.existingProjectileHover)s.arcActive=false;
   }
   if(!s.existingProjectileHover && !s.arcActive && atFireballEntry &&
      s.ordinaryJump && s.lastId==id &&
      normalJumpAction(s.lastAction) &&
      (s.lastMode==0x0604u ||
       (s.dashJump && dashArcMode(s.lastAction,s.lastMode))) &&
      s.lastFrame!=~0u && s.lastFrame+1u==frame){
    s.arcActive=true;
    s.arcVX=s.lastJumpVX;
    s.arcVY=s.lastJumpVY;
    logEvent(frame,i,s.dashJump?"DASH_BEGIN":"NORMAL_BEGIN",
             action,y,floor,nativeVX,nativeVY,s.arcVX,s.arcVY);
   }else if(atFireballEntry && !s.arcActive){
    // Either the native superjump/canceled-air hover, or the
    // deliberate active-projectile rate limit.
    logEvent(frame,i,
             s.existingProjectileHover?"PROJECTILE_HOVER":"NATIVE_HOVER",
             action,y,floor,nativeVX,nativeVY,nativeVX,nativeVY);
     // Distinguish a missed launch gate from the intentional projectile limit.
     std::fprintf(stderr,
        "XMVSF AKUMA_HOVER_CONTEXT frame=%u side=%u prev_action=%04X prev_mode=%04X "
        "ordinary=%u dash=%u projectiles=%u cast_script=%06X mode=%04X\n",
        frame,i+1u,s.lastAction,s.lastMode,unsigned(s.ordinaryJump),
        unsigned(s.dashJump),s.airFireballCount,XM87142::ramL(ram,p+0x34u),mode);
   }
   if(s.arcActive && fireball && !s.landingArmed){
    // Native movement still owns positions, walls and collision. We
    // modify only the existing CPS2 16.16 velocity registers after
    // the ROM's slower air-fireball gravity has run this frame.
    // Normal jump gravity and drag are taken from the F10 trace.
    s.arcVX=dragX(s.arcVX);
    s.arcVY+=GRAVITY;
    if(s.arcVY>12LL*FIXED)s.arcVY=12LL*FIXED;
    if(s.arcVY< -12LL*FIXED)s.arcVY= -12LL*FIXED;
    setFixed(ram,p+0x14u,s.arcVX);
    setFixed(ram,p+0x1Cu,s.arcVY);
    // Light event-only sample verifies that native Y/X coordinates
    // follow the new velocity, without producing per-frame logs.
    if(frame%12u==0u)
     logEvent(frame,i,"ARC_SAMPLE",action,y,floor,
              nativeVX,nativeVY,s.arcVX,s.arcVY);
   }
   if(jump && s.ordinaryJump && (mode==0x0604u ||
       (s.dashJump && dashArcMode(action,mode)))){
    // Record the last genuine ROM jump velocity immediately before
    // Akuma's fireball cancels it. No artificial launch is created.
    s.lastJumpVX=nativeVX;
    s.lastJumpVY=nativeVY;
   }
   // Identify Akuma's own *new* projectile links, born while this
   // air fireball is executing. Register AFTER the entry decision:
   // a fireball cannot make itself count as an already-out shot.
   // Tracking linked identity (not attack boxes) handles startup
   // before the fireball's offensive hitbox is activated.
   // Source F10 87.388/389: the same LP/MP/HP air-fireball
   // scripts also run in native mode 2A28 (superjump/air cancels).
   // They must count as outstanding projectiles too, even though
   // the custom 2A06 normal-jump arc does not apply to them.
   const bool firedAirShot=actor && move.action!=0u &&
       (mode==0x2A06u || mode==0x2A28u) &&
       d6==8u && step>=2u && nativeScript(rom,romSize,move,script);
   if(firedAirShot && s.lastFrame!=~0u){
    for(unsigned j=0u;j<currentCount && s.airFireballCount<12u;++j){
     const unsigned object=currentLinks[j];
     if(!hasObject(s.priorLinks,s.priorCount,object) &&
        !hasObject(s.airFireballs,s.airFireballCount,object)){
      s.airFireballs[s.airFireballCount++]=object;
      projectileNote(frame,i,"TRACKED",action,object,s.airFireballCount);
     }
    }
   }
   s.priorCount=currentCount;
   for(unsigned j=0u;j<currentCount;++j)s.priorLinks[j]=currentLinks[j];
   if(!jump && !fireball){
    s.ordinaryJump=false;s.dashJump=false;
   }
   s.lastFrame=frame;s.lastAction=action;s.lastMode=mode;
   s.lastId=id;s.lastY=y;
  }
 }
};
static inline State& state(){static State s;return s;}
} // namespace XM87386AirArc

namespace XM87385Tatsu {
static inline void writeW(std::uint8_t* ram,unsigned p,unsigned v){
 ram[(p&65535u)]=std::uint8_t(v>>8);
 ram[((p+1u)&65535u)]=std::uint8_t(v);
}
static inline void writeL(std::uint8_t* ram,unsigned p,unsigned v){
 writeW(ram,p,v>>16u);writeW(ram,p+2u,v);
}
static inline std::int64_t signedL(const std::uint8_t* ram,unsigned p){
 const std::uint32_t u=XM87142::ramL(ram,p);
 return u&0x80000000u ? std::int64_t(u)-0x100000000LL : std::int64_t(u);
}
static inline bool enabled(){
 const char* v=std::getenv("XM87385_AKUMA_TATSU");
 return !v || std::strcmp(v,"0")!=0;
}
static inline void event(const char* type,unsigned frame,unsigned side,
                         unsigned move,int ay,int vy,
                         std::int64_t before,std::int64_t after){
 std::fprintf(stderr,
     "XM87.385 AKUMA_TATSU_%s frame=%u side=%u action=%04X "
     "attackerY=%d victimY=%d before=%lld after=%lld\n",
     type,frame,side+1u,move,ay,vy,
     (long long)before,(long long)after);
 const char* name=std::getenv("XM87385_AKUMA_TATSU_LOG");
 if(!name||!*name)return;
 FILE* f=std::fopen(name,"ab");
 if(!f)return;
 std::fprintf(f,"%u\t%u\t%s\t%04X\t%d\t%d\t%lld\t%lld\n",
     frame,side+1u,type,move,ay,vy,
     (long long)before,(long long)after);
 std::fclose(f);
}
static inline unsigned attackRecord(unsigned act){
 switch(act){
 case 0x2C40u:return 0x0E9C9Au; // LK
 case 0x2C42u:return 0x0E9CCEu; // MK
 case 0x2C44u:return 0x0E9D02u; // HK
 default:return 0u;
 }
}
static inline unsigned tailRecord(unsigned action){
 switch(action){
 case 0x2C46u:return 0x0E9D16u; // LK landing
 case 0x2C48u:return 0x0E9D2Au; // MK landing
 case 0x2C4Au:return 0x0E9D3Eu; // HK landing
 default:return 0u;
 }
}
struct Side {
 unsigned frame=~0u,previousAction=~0u,previousFighter=~0u;
 unsigned previousVictimFighter=~0u,lastHitFrame=~0u;
 std::int64_t previousVictimVy=0;
 bool primed=false;
};
struct State {
 Side sides[2];
 void reset(){sides[0]=Side{};sides[1]=Side{};}
 void afterCpu(std::uint8_t* ram,const std::uint8_t* rom,
               unsigned romSize,unsigned now,const char* driver,
               bool v4,bool runahead){
  if(!v4||runahead||!enabled()||!ram||!rom||!driver||
     !XM87142::map().ready||
     XM87142::ramB(ram,0x5000u)!=8u){
   reset();return;
  }
  // Required ROM addresses must exist; native pointers are validated
  // below against fixed action-script pairs from the uploaded capture.
  if(romSize<0x0E9D4Eu){reset();return;}
  for(unsigned s=0;s<2u;++s){
   Side& st=sides[s];
   if(st.frame==now)continue;
   if(st.frame!=~0u && (now<st.frame||now-st.frame>2u))st=Side{};
   const unsigned p=0x4000u+s*0x400u;
   const unsigned other=0x4000u+(1u-s)*0x400u;
   const unsigned id=XM87142::ramW(ram,p+0x52u);
   const unsigned action=XM87142::ramW(ram,p+0x60u);
   const unsigned victimId=XM87142::ramW(ram,other+0x52u);
   const unsigned y=XM87142::ramW(ram,p+0x10u);
   const unsigned vy=XM87142::ramW(ram,other+0x10u);
   const unsigned floorA=XM87142::ramW(ram,p+0x254u);
   const unsigned floorB=XM87142::ramW(ram,other+0x254u);
   const std::int64_t nativeVy=signedL(ram,other+0x1Cu);
   const unsigned script=XM87142::scriptRef(ram,p+0x34u);
   const unsigned anim=XM87142::ramW(ram,p+0x42u);
   const unsigned step=XM87142::ramW(ram,p+0x08u);
   if(id==0x001Eu && victimId!=0u && victimId!=0x001Eu &&
      floorA>=32u && floorA<2048u && floorB>=32u && floorB<2048u){
    // Detect actual ROM-launched upward velocity *on a connected kick*
    // rather than continuously writing vy while the move is active.
    // The two supplied captures contain 9 such impulse edges across
    // all three strengths, and no unrelated action matches the gate.
    const unsigned active=attackRecord(action);
    const unsigned victimAction=XM87142::ramW(ram,other+0x60u);
    const unsigned victimStep=XM87142::ramW(ram,other+0x08u);
    const unsigned attackHit=XM87142::ramW(ram,p+0x70u);
    const unsigned attackMode=XM87142::ramW(ram,p+0xA0u);
    const unsigned attackD6=XM87142::ramB(ram,p+0xD6u);
    const int xA=int(XM87142::ramW(ram,p+0x0Cu));
    const int xB=int(XM87142::ramW(ram,other+0x0Cu));
    const int diff=xA-xB;
    const bool close=diff>=-96 && diff<=96;
    const bool newUpImpulse=st.primed &&
       st.previousFighter==id && st.previousVictimFighter==victimId &&
       nativeVy<-(2LL<<16) &&
       st.previousVictimVy-nativeVy>=(4LL<<16) &&
       (st.lastHitFrame==~0u||now-st.lastHitFrame>=4u);
    if(active && XM87142::romW(rom,romSize,active+6u)==0x661Cu && script==active && anim==0x661Cu &&
       step==2u && attackMode==0x2A28u && attackD6==0x1Cu &&
       attackHit==0x004Fu && victimAction==0x1C16u &&
       victimStep==2u && y+12u<floorA && vy+12u<floorB &&
       close && newUpImpulse){
      // Native Akuma Tatsu descends at +8.0 pixels/frame in both
      // supplied traces. Pull the opponent toward his *current*
      // vertical plane over ~4 frames while remaining downward.
      // Relative vertical error influences each hit separately.
      const std::int64_t akumaVy=signedL(ram,p+0x1Cu);
      const std::int64_t base=akumaVy>0 && akumaVy<=(12LL<<16)?
          akumaVy:(8LL<<16);
      std::int64_t target=base+std::int64_t(int(y)-int(vy))*16384LL;
      if(target<(5LL<<16))target=5LL<<16;
      if(target>(11LL<<16))target=11LL<<16;
      writeL(ram,other+0x1Cu,std::uint32_t(target));
      st.lastHitFrame=now;
      event("HIT_DOWN",now,s,action,int(y),int(vy),nativeVy,target);
    }
    // When the native kick reaches its landing tail, shorten only
    // the ORIGINAL positive animation countdown, never force neutral.
    const unsigned tail=tailRecord(action);
    if(tail && st.primed && st.previousFighter==id &&
       st.previousAction==action-6u &&
       XM87142::romW(rom,romSize,tail+6u)==0x4C52u && script==tail && anim==0x4C52u && step==4u &&
       y+12u>=floorA){
      const unsigned t=XM87142::ramW(ram,p+0x3Eu);
      if(t>3u && t<0x1000u){
       writeW(ram,p+0x3Eu,3u);
       event("LAND_3F",now,s,action,int(y),int(vy),t,3u);
      }else{
       event("LAND_TIMER_NOT_POSITIVE",now,s,action,
             int(y),int(vy),t,t);
      }
    }
   }
   st.frame=now;st.previousAction=action;st.previousFighter=id;
   st.previousVictimFighter=victimId;
   st.previousVictimVy=signedL(ram,other+0x1Cu);
   st.primed=true;
  }
 }
};
inline State& state(){static State s;return s;}
} // namespace XM87385Tatsu

namespace XM87375Teleport {
struct Side {
    unsigned previousAction=~0u,previousId=~0u,lastFrame=~0u;
    unsigned start=0u;
    bool shortened=false;
};
struct State {
    Side side[2];
    void reset(){side[0]=Side{};side[1]=Side{};}
};
inline State& state(){static State s;return s;}
inline bool enabled(){
    const char* v=std::getenv("XM87375_AKUMA_TELEPORT_RECOVERY");
    return !v || std::strcmp(v,"0")!=0;
}
inline void writeWord(std::uint8_t* ram,unsigned address,unsigned value){
    ram[(address&65535u)]=std::uint8_t(value>>8u);
    ram[((address+1u)&65535u)]=std::uint8_t(value);
}
inline void afterCpu(std::uint8_t* ram,const std::uint8_t* rom,
                     unsigned romSize,unsigned now,const char* driver,
                     bool version4,bool runahead){
    State& st=state();
    if(!version4 || runahead || !ram || !rom || !driver ||
       !XM87142::map().ready ||
       XM87142::ramB(ram,0x5000u)!=8u){
        st.reset();return;
    }
    const unsigned target=0x0EB372u;
    // Verify the actual US ROM frame; never trust just a RAM pointer
    // on an unrecognized regional variant or a corrupted actor.
    const bool targetVerified=target<=romSize &&
        romSize-target>=16u &&
        XM87142::romW(rom,romSize,target+6u)==0x4FAEu;
    for(unsigned side=0u;side<2u;++side){
        Side& t=st.side[side];
        if(t.lastFrame==now)continue;
        if(t.lastFrame!=~0u && now<t.lastFrame)t=Side{};
        const unsigned p=0x4000u+0x400u*side;
        const unsigned id=XM87142::ramW(ram,p+0x52u);
        const unsigned action=XM87142::ramW(ram,p+0x60u);
        // Report the real original 68000 return from recovery, not a
        // host-written idle action or an assumed one-frame success.
        if(t.shortened && (action!=0x2C3Au || id!=0x1Eu)){
            if(id==0x1Eu){
                std::fprintf(stderr,
                    "XM87.375 AKUMA_TELEPORT_EXIT frame=%u side=%u "
                    "recovery_frames=%u target=1 next_action=%04X\n",
                    now,side+1u,now-t.start,action);
            }
            t.shortened=false;
        }
        const bool entry=enabled() && targetVerified &&
            t.previousId==0x1Eu && id==0x1Eu &&
            t.previousAction==0x2C38u && action==0x2C3Au &&
            XM87142::ramW(ram,p+0x08u)==6u &&
            (XM87142::ramW(ram,p+0xA0u)&0xFF00u)==0x2A00u &&
            XM87142::scriptRef(ram,p+0x34u)==target &&
            XM87142::scriptRef(ram,p+0x38u)==target &&
            XM87142::ramW(ram,p+0x42u)==0x4FAEu;
        if(entry){
            const unsigned before=XM87142::ramW(ram,p+0x3Eu);
            if(before>1u && before<0x1000u){
                // The native animation runner's positive countdown.
                // No synthetic action/neutral/hitbox or movement writes.
                writeWord(ram,p+0x3Eu,1u);
                t.shortened=true;t.start=now;
                std::fprintf(stderr,
                    "XM87.375 AKUMA_TELEPORT_TAIL frame=%u side=%u "
                    "2C3A/0006 script=0EB372 native_timer=%u->1\n",
                    now,side+1u,before);
            }else{
                std::fprintf(stderr,
                    "XM87.375 AKUMA_TELEPORT_TIMER_UNCHANGED frame=%u "
                    "side=%u timer=%u (not a positive hold)\n",
                    now,side+1u,before);
            }
        }
        t.previousAction=action;t.previousId=id;t.lastFrame=now;
    }
}
} // namespace XM87375Teleport

namespace XM87370Akuma {
static const unsigned targetFrames=67u;
struct Move {
    unsigned action, modeMask, d6, rootScript, rootAnim;
    unsigned chargeScript, chargeAnim, extraHold, finalScript;
    const char* label;
};
static inline Move airMove(){
    return {0x2E06u,0u,0x0Au,0x0EB87Au,0x59FAu,
            0x0EB8BAu,0x64D4u,0u,0x0EB8CAu,"AIR_2E06"};
}
static inline Move groundMove(){
    return {0x2E02u,0x2A28u,0x1Au,0x0EB692u,0x67F8u,
            0x0EB6A2u,0x6832u,0u,0x0EB762u,"QCB_PPP_2E02"};
}
static inline void putW(std::uint8_t* r,unsigned p,unsigned v){
    r[(p&65535u)]=std::uint8_t(v>>8u);
    r[((p+1u)&65535u)]=std::uint8_t(v);
}
static inline void putL(std::uint8_t* r,unsigned p,unsigned v){
    putW(r,p,v>>16u);putW(r,p+2u,v);
}
struct Tracker {
    bool active=false,deadlineNudged=false;
    unsigned entered=0u,action=0u;
};
struct State {Tracker side[2];};
static inline State& state(){static State s;return s;}
static inline bool enabled(const Move& m){
    const char* all=std::getenv("XM87371_AKUMA_SUPER_STARTUP");
    if(all && std::strcmp(all,"0")==0)return false;
    const char* air=std::getenv("XM87370_AKUMA_AIR_SUPER_FAST");
    if(m.action==0x2E06u && air && std::strcmp(air,"0")==0)return false;
    return true;
}
// The original charge-pose ROM timer is much too long for a connecting
// airborne fireball. Clamp the replacement to a small positive count:
// zero is an original animation-runner sentinel and is never written.
static inline unsigned airChargeFrames(){
    const char* value=std::getenv("XM87372_AKUMA_AIR_CHARGE_FRAMES");
    if(!value || !*value)return 2u;
    char* end=nullptr;
    const unsigned long count=std::strtoul(value,&end,10);
    return end && *end==0 && count>=1ul && count<=16ul ?
        static_cast<unsigned>(count):2u;
}
static inline bool matches(const std::uint8_t* r,unsigned p,
                           const Move& m,bool atRoot){
    if(!r || XM87142::ramW(r,p)==0u ||
       XM87142::ramW(r,p+0x52u)!=0x001Eu ||
       XM87142::ramW(r,p+0x60u)!=m.action ||
       XM87142::ramW(r,p+0x08u)!=2u ||
       XM87142::ramB(r,p+0xD6u)!=m.d6)return false;
    const unsigned mode=XM87142::ramW(r,p+0xA0u);
    const unsigned y=XM87142::ramW(r,p+0x10u);
    const unsigned floor=XM87142::ramW(r,p+0x254u);
    if(floor<24u || floor>=2048u)return false;
    if(m.action==0x2E06u){
        // 87.368: 2A28, 87.370: 2A1C. Both are genuine airborne
        // Akuma 2E06 with identical original ROM startup records.
        if((mode!=0x2A1Cu && mode!=0x2A28u) || y+24u>=floor)return false;
    }else if(mode!=m.modeMask || y+16u<floor || y>floor+16u)return false;
    if(!atRoot)return true;
    return XM87142::scriptRef(r,p+0x34u)==m.rootScript &&
           XM87142::scriptRef(r,p+0x38u)==m.rootScript+16u &&
           XM87142::ramW(r,p+0x42u)==m.rootAnim &&
           XM87142::ramW(r,p+0x3Eu)>0u &&
           XM87142::ramW(r,p+0x3Eu)<0x1000u;
}
static inline bool beforeCpu(std::uint8_t* r,const std::uint8_t* rom,
                             unsigned romSize,unsigned frame,const char* driver,
                             bool version4,bool runahead){
    if(!version4 || runahead || !r || !rom || !driver ||
       !XM87142::map().ready)return false;
    bool patched=false;
    for(unsigned side=0u;side<2u;++side){
        const unsigned p=0x4000u+side*0x400u;
        Tracker& t=state().side[side];
        const Move m=XM87142::ramW(r,p+0x60u)==0x2E06u?
            airMove():groundMove();
        if(t.active){
            if(XM87142::ramW(r,p+0x52u)!=0x001Eu ||
               XM87142::ramW(r,p+0x60u)!=t.action ||
               frame<t.entered || frame-t.entered>180u){
                t=Tracker{};
            }else if(m.action==0x2E02u && !t.deadlineNudged && enabled(m) &&
                     frame==t.entered+targetFrames &&
                     matches(r,p,m,false) &&
                     XM87142::scriptRef(r,p+0x34u)==m.finalScript){
                // Only the final original-ROM startup record. If native
                // frame-count drift adds one tick, shorten its *remaining*
                // animation countdown; never force a controller stage.
                const unsigned left=XM87142::ramW(r,p+0x3Eu);
                if(left>1u && left<0x100u){
                    putW(r,p+0x3Eu,1u);
                    t.deadlineNudged=true;
                    std::fprintf(stderr,
                        "XM87.371 AKUMA_FINAL_COUNTDOWN frame=%u side=%u "
                        "move=%s remaining=%u->1 target=%u\n",
                        frame,side+1u,m.label,left,targetFrames);
                }
            }
        }
        if(t.active || !enabled(m) || !matches(r,p,m,true))continue;
        const unsigned selector=m.action&0xFFu;
        const XM87142::Lookup root=XM87142::resolve(
            rom,romSize,0x1Eu,0x2Eu,selector);
        if(!root.valid || root.script!=m.rootScript ||
           root.animation!=m.rootAnim || m.chargeScript>romSize ||
           romSize-m.chargeScript<16u ||
           XM87142::romW(rom,romSize,m.chargeScript+6u)!=m.chargeAnim)
            continue;
        const unsigned duration=XM87142::romW(rom,romSize,m.chargeScript+2u);
        if(duration<1u || duration>32u || duration+m.extraHold>64u)continue;
        const unsigned appliedDuration=m.action==0x2E06u ?
            airChargeFrames():duration+m.extraHold;
        // Keep +60 action, +08 controller step, +A0 mode, +D6 native
        // move, +4E super meter/timer, and *all* projectile state intact.
        // Air: original charge pose, but close to its last frame, not
        // the first frame of a 52f hold. Ground is unchanged from 87.371.
        putL(r,p+0x34u,XM87142::nativeAddress(m.chargeScript));
        putL(r,p+0x38u,XM87142::nativeAddress(m.chargeScript+16u));
        putW(r,p+0x3Eu,appliedDuration);
        putW(r,p+0x42u,m.chargeAnim);
        t.active=true;t.deadlineNudged=false;
        t.entered=frame?frame-1u:frame;
        t.action=m.action;
        patched=true;
        std::fprintf(stderr,
            "XM87.372 AKUMA_SUPER_CHARGE frame=%u side=%u move=%s "
            "script=%06X->%06X original_duration=%u applied_duration=%u "
            "ryu_reference=%u\n",
            frame,side+1u,m.label,m.rootScript,m.chargeScript,
            duration,appliedDuration,targetFrames);
    }
    return patched;
}
static inline void afterCpu(const std::uint8_t* r,unsigned frame){
    if(!r)return;
    for(unsigned side=0u;side<2u;++side){
        Tracker& t=state().side[side];
        if(!t.active)continue;
        const unsigned p=0x4000u+side*0x400u;
        const unsigned action=XM87142::ramW(r,p+0x60u);
        const unsigned step=XM87142::ramW(r,p+0x08u);
        const bool isAir=t.action==0x2E06u;
        const unsigned attackAction=isAir?0x2E08u:0x2E02u;
        if(XM87142::ramW(r,p+0x52u)==0x001Eu &&
           action==attackAction && step>=4u){
            const unsigned elapsed=frame>=t.entered?frame-t.entered:0u;
            std::fprintf(stderr,
                "XM87.372 AKUMA_NATIVE_ATTACK_BEGIN frame=%u side=%u "
                "move=%s elapsed=%u ryu_reference=%u delta=%d\n",
                frame,side+1u,isAir?"AIR_2E06":"QCB_PPP_2E02",
                elapsed,targetFrames,int(elapsed)-int(targetFrames));
            t=Tracker{};
        }else if(XM87142::ramW(r,p+0x52u)!=0x001Eu ||
                 (action!=t.action && action!=attackAction) ||
                 frame<t.entered || frame-t.entered>180u){
            t=Tracker{};
        }
    }
}
} // namespace XM87370Akuma

struct Mechanics {
    XM87386AirArc::State arc;
    XM87385Tatsu::State tatsu;
    void reset(){
        arc.reset();tatsu.reset();
        XM87375Teleport::state().reset();
        XM87370Akuma::state()=XM87370Akuma::State{};
    }
    bool prepare(const uint8_t* rom,unsigned size,bool enabled){
        if(!enabled){reset();return false;}
        XM87142::map().verify(rom,size);
        if(!XM87142::map().ready){reset();return false;}
        return true;
    }
    void before(uint8_t* ram,const uint8_t* rom,unsigned size,unsigned frame,bool enabled){
        if(!prepare(rom,size,enabled))return;
        XM87370Akuma::beforeCpu(ram,rom,size,frame,"xmvsf",true,false);
    }
    void after(uint8_t* ram,const uint8_t* rom,unsigned size,unsigned frame,bool enabled){
        if(!prepare(rom,size,enabled))return;
        XM87370Akuma::afterCpu(ram,frame);
        XM87375Teleport::afterCpu(ram,rom,size,frame,"xmvsf",true,false);
        tatsu.afterCpu(ram,rom,size,frame,"xmvsf",true,false);
        arc.afterCpu(ram,rom,size,frame,"xmvsf",true,false);
    }
    template<class Archive> void serialize(Archive& ar){
        ar.Pod(arc);ar.Pod(tatsu);
        ar.Pod(XM87375Teleport::state());ar.Pod(XM87370Akuma::state());
    }
};
static_assert(std::is_trivially_copyable_v<XM87386AirArc::State>);
static_assert(std::is_trivially_copyable_v<XM87385Tatsu::State>);
static_assert(std::is_trivially_copyable_v<XM87375Teleport::State>);
static_assert(std::is_trivially_copyable_v<XM87370Akuma::State>);
} // namespace cps2recomp::xmvsf_akuma
