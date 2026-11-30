// Recomp port of the proven FBNeo 87.121/87.219 Cyclops air-throw release.
// Guest RAM is big-endian, unlike FBNeo's word-swapped CpsRamFF.
// All saved controller fields and the 24-native-frame timing follow that source.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
namespace cps2recomp::xmvsf_cyclops {
inline constexpr unsigned ReleaseDelayFrames=24, ComboNeutralAgeFrames=96, RecentAirAgeFrames=24;
inline bool airFlag(unsigned f){return f==1u||f==2u;}
inline unsigned b(const uint8_t* r,unsigned a){return r[a&0xffffu];}
inline unsigned w(const uint8_t* r,unsigned a){return (b(r,a)<<8)|b(r,a+1);}
inline uint32_t d(const uint8_t* r,unsigned a){return (uint32_t(w(r,a))<<16)|w(r,a+2);}
inline void sb(uint8_t* r,unsigned a,unsigned v){r[a&0xffffu]=uint8_t(v);}
inline void sw(uint8_t* r,unsigned a,unsigned v){sb(r,a,v>>8);sb(r,a+1,v);}
inline void sd(uint8_t* r,unsigned a,uint32_t v){sw(r,a,v>>16);sw(r,a+2,v);}
struct AirState {
    unsigned action,frame;
    // Original airborne action's live animation/physics/control values.
    std::uint32_t velocityX,motionX,velocityY,gravity,script,scriptNext;
    unsigned step06,step08,ctl3C,ctl3E,anim42,ctl44,ctl4C;
    unsigned step64,step66,ctl82,modeA0,ctlA4,flagAA,ctlD2,ctlD4;
    bool valid;
    AirState():action(0),frame(0),velocityX(0),motionX(0),velocityY(0),gravity(0),
      script(0),scriptNext(0),step06(0),step08(0),ctl3C(0),ctl3E(0),anim42(0),
      ctl44(0),ctl4C(0),step64(0),step66(0),ctl82(0),modeA0(0),ctlA4(0),
      flagAA(0),ctlD2(0),ctlD4(0),valid(false){}
};
static inline AirState observeAir(const std::uint8_t* r,unsigned p,unsigned f){
    AirState s;
    s.action=w(r,p+0x60);s.frame=f;
    s.velocityX=d(r,p+0x14);s.motionX=d(r,p+0x18);
    s.velocityY=d(r,p+0x1C);s.gravity=d(r,p+0x20);
    s.script=d(r,p+0x34);s.scriptNext=d(r,p+0x38);
    s.step06=w(r,p+0x06);s.step08=w(r,p+0x08);
    s.ctl3C=w(r,p+0x3C);s.ctl3E=w(r,p+0x3E);
    s.anim42=w(r,p+0x42);s.ctl44=w(r,p+0x44);s.ctl4C=w(r,p+0x4C);
    s.step64=w(r,p+0x64);s.step66=w(r,p+0x66);s.ctl82=w(r,p+0x82);
    s.modeA0=w(r,p+0xA0);s.ctlA4=w(r,p+0xA4);s.flagAA=w(r,p+0xAA);
    s.ctlD2=w(r,p+0xD2);s.ctlD4=w(r,p+0xD4);
    s.valid=true;return s;
}
static inline void restoreAir(std::uint8_t* r,unsigned p,const AirState& s){
    // Restore the original airborne controller except for horizontal
    // velocity, which must be neutral on release; do not start a jump.
    sw(r,p+0x06,s.step06);sw(r,p+0x08,s.step08);
    // TEST 87.218: cancel pre-grab forward momentum on release.
    // The original airborne snapshot is still used for EVERY other
    // controller field. Only +14 (horizontal velocity) is neutralized;
    // +18 movement state, +1C vertical velocity, gravity, and world
    // X/Y are preserved. Never zero it during the grab itself.
    sd(r,p+0x14,0u);sd(r,p+0x18,s.motionX);
    sd(r,p+0x1C,s.velocityY);sd(r,p+0x20,s.gravity);
    sd(r,p+0x34,s.script);sd(r,p+0x38,s.scriptNext);
    sw(r,p+0x3C,s.ctl3C);sw(r,p+0x3E,s.ctl3E);
    sw(r,p+0x42,s.anim42);sw(r,p+0x44,s.ctl44);sw(r,p+0x4C,s.ctl4C);
    sw(r,p+0x60,s.action);sw(r,p+0x64,s.step64);sw(r,p+0x66,s.step66);
    sw(r,p+0x82,s.ctl82);sw(r,p+0xA0,s.modeA0);sw(r,p+0xA4,s.ctlA4);
    sw(r,p+0xAA,s.flagAA);sw(r,p+0xD2,s.ctlD2);sw(r,p+0xD4,s.ctlD4);
    // World X/Y (+0C/+10), fighter ID, health, super meter, enemy untouched.
}

struct Side {
    AirState neutral,combo,selected;
    bool valid=false,armed=false,waiting=false;
    unsigned previous=0,ticks=0,attempt=0;
};
struct Tracker {
    Side sides[2]{};
    unsigned lastFrame=~0u;
    bool active=false;
    void reset(){*this=Tracker{};}
    static bool recent(const AirState& s,unsigned frame,unsigned age){
        return s.valid&&frame>=s.frame&&frame-s.frame<=age;
    }
    static void trace(unsigned frame,unsigned side,const Side& s,const char* event,
                      const uint8_t* r,unsigned p){
        if(std::getenv("XMVSF_CYCLOPS_TRACE"))
            std::fprintf(stderr,"XMVSF CYCLOPS %s frame=%u side=%u throw=%u ticks=%u action=%04X mode=%02X air=%02X y=%u floor=%u saved=%04X\n",
                event,frame,side+1,s.attempt,s.ticks,w(r,p+0x60),b(r,p+0xa0),
                b(r,p+0xaa),w(r,p+0x10),w(r,p+0x254),s.selected.action);
    }
    void frame(unsigned f,uint8_t* r,bool enabled){
        if(!r||!enabled||b(r,0x5000)!=8u){if(active)reset();return;}
        if(active&&f<lastFrame)reset();
        if(active&&lastFrame==f)return;
        active=true;lastFrame=f;
        for(unsigned i=0;i<2;++i){
            const unsigned p=0x4000u+i*0x400u;
            auto& s=sides[i];
            // Original actor/bank checks, plus verified Europe character ID.
            if(w(r,p+0x52)!=0x02u||w(r,p+0x40)!=0x0021u||w(r,p)!=0x0101u){
                s=Side{};continue;
            }
            const unsigned action=w(r,p+0x60),mode=b(r,p+0xa0),air=b(r,p+0xaa);
            const bool neutral=(action==0x0200u||action==0x0202u)&&(airFlag(air)||mode==0x1cu);
            const bool combo=action>=0x0200u&&action<=0x021eu&&!neutral&&mode==0x1cu&&airFlag(air);
            if(neutral)s.neutral=observeAir(r,p,f);
            if(combo)s.combo=observeAir(r,p,f);
            if(s.valid&&action==0x200cu&&s.previous!=0x200cu){
                ++s.attempt;s.ticks=0;s.waiting=false;s.armed=false;s.selected=AirState{};
                if(recent(s.neutral,f,ComboNeutralAgeFrames)){s.selected=s.neutral;s.armed=true;}
                else if(recent(s.combo,f,RecentAirAgeFrames)){s.selected=s.combo;s.armed=true;}
                trace(f,i,s,s.armed?"THROW_CAPTURE":"NO_AIRBORNE_BASELINE",r,p);
            }
            if(s.valid&&s.previous==0x200cu&&action==0x200eu){
                s.waiting=s.armed;s.armed=false;s.ticks=0;
                trace(f,i,s,s.waiting?"GRAB_ENDED":"GRAB_ENDED_UNARMED",r,p);
            }else if(s.waiting){
                const bool inThrow=(action&0xffe0u)==0x2000u||mode==0x32u;
                if(!inThrow){
                    s.waiting=false;trace(f,i,s,"RELEASE_CANCEL",r,p);
                }else if(++s.ticks>=ReleaseDelayFrames){
                    // Do not synthesize a jump or touch the opponent, X/Y,
                    // health or meter. Restore only the captured controller.
                    restoreAir(r,p,s.selected);
                    s.waiting=false;
                    trace(f,i,s,"RELEASED",r,p);
                }
            }
            if(action!=0x200cu&&action!=0x200eu&&!neutral&&!s.waiting)s.armed=false;
            s.previous=w(r,p+0x60);s.valid=true;
        }
    }
};
static_assert(std::is_trivially_copyable_v<Tracker>);
}
