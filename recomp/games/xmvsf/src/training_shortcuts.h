// Stage18 FBNeo position shortcut, translated to big-endian guest RAM.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
namespace cps2recomp::xmvsf_training {
inline unsigned b(const uint8_t* r,unsigned a){return r[a&0xffffu];}
inline unsigned w(const uint8_t* r,unsigned a){return (b(r,a)<<8)|b(r,a+1);}
inline uint32_t d(const uint8_t* r,unsigned a){return (uint32_t(w(r,a))<<16)|w(r,a+2);}
inline void sd(uint8_t* r,unsigned a,uint32_t v){
    for(unsigned i=0;i<4;++i)r[(a+i)&0xffffu]=uint8_t(v>>(24-8*i));
}
inline bool Live(const uint8_t* r){
    return r&&b(r,0x5000)==8u&&d(r,0xa014)==0x00ff4000u&&
           b(r,0x4000)!=0u&&b(r,0x4400)!=0u;
}
struct Position {
    bool held[2]{};
    unsigned request[2]{};
    void Before(uint8_t* r,uint16_t* players,bool enabled,
                uint16_t start,uint16_t left,uint16_t right){
        request[0]=request[1]=0;
        if(!enabled||!Live(r)){held[0]=held[1]=false;return;}
        for(unsigned i=0;i<2;++i){
            const bool s=players[i]&start,l=players[i]&left,q=players[i]&right;
            if(!s)held[i]=false;
            if(s&&l!=q){
                if(!held[i]){request[i]=l?1u:2u;held[i]=true;}
                players[i]&=uint16_t(~start);
            }
        }
    }
    void After(uint8_t* r,bool enabled){
        const unsigned player=request[0]?0u:1u,desired=request[player];
        request[0]=request[1]=0;
        if(!desired||!enabled||!Live(r))return;
        constexpr unsigned p=0x4000u,q=0x4400u;
        const auto x=d(r,p+0x0c),y=d(r,q+0x0c);
        const int separation=int(w(r,p+0x0c))-int(w(r,q+0x0c));
        if(!separation||separation< -2048||separation>2048)return;
        const bool p1Left=player==0?desired==1:desired==2;
        const bool changed=p1Left!=(x<y);
        if(changed){
            sd(r,p+0x0c,y);sd(r,q+0x0c,x);
            r[p+0x4b]=uint8_t((r[p+0x4b]&~1u)|(p1Left?0u:1u));
            r[q+0x4b]=uint8_t((r[q+0x4b]&~1u)|(p1Left?1u:0u));
        }
        if(std::getenv("XMVSF_TRAINING_TRACE"))
            std::fprintf(stderr,"XMVSF TRAINING POSITION P%u desired=%s changed=%u x1=%08X x2=%08X\n",
                player+1,desired==1?"LEFT":"RIGHT",unsigned(changed),x,y);
    }
};
static_assert(std::is_trivially_copyable_v<Position>);
}

// Original proven training state machines; these contain no FBNeo API calls.
// XM87.107: both presets belong to P2's two individual dummy characters.
// P1 must never receive a preset write. A dummy keeps its own preset
// regardless of which P2 RAM slot the native tag handoff places it in.
namespace XM87105HP {
static const unsigned MAX_HP=144u;
static inline unsigned p2Base(unsigned slot){return slot<2u?0xFF4400u+0x800u*slot:0u;}
struct State {
    unsigned tick[2]={10u,10u}; // P2 Dummy 1, P2 Dummy 2
    bool pending[2]={true,true};
    bool needsSlot[2]={true,true};
    unsigned identity[2]={0u,0u};
    bool known[2]={false,false};
    unsigned lastIdentity[2]={0u,0u};
    bool observed[2]={false,false};
    unsigned slotOwner[2]={0u,1u};
    bool combat=false;
    static unsigned amount(unsigned t){return (MAX_HP*t+5u)/10u;}
    unsigned target(unsigned dummy) const{return dummy<2u?amount(tick[dummy]):0u;}
    unsigned percent(unsigned dummy) const{return dummy<2u?tick[dummy]*10u:0u;}
    unsigned activeDummy() const{return slotOwner[0];}
    unsigned activeTarget() const{return target(activeDummy());}
    void change(unsigned dummy,int direction){
        if(dummy>=2u||direction==0)return;
        tick[dummy]=direction>0?(tick[dummy]==10u?1u:tick[dummy]+1u):
                                 (tick[dummy]==1u?10u:tick[dummy]-1u);
        pending[dummy]=true;
    }
    void queueAll(){pending[0]=pending[1]=true;needsSlot[0]=needsSlot[1]=true;}
    void seeCombat(bool live){
        if(!live){combat=false;known[0]=known[1]=false;
            observed[0]=observed[1]=false;
            slotOwner[0]=0u;slotOwner[1]=1u;return;}
        if(!combat){queueAll();combat=true;}
    }
    // Character index +0x53 is observed from P2 fighter RAM, never P1.
    // First valid point character is Dummy 1, first valid reserve is Dummy 2.
    // Later, match the character index rather than its current RAM slot.
    // This also handles reserve initialization only when it first tags in.
    unsigned observe(unsigned slot,unsigned charId,bool valid){
        if(slot>=2u)return 2u;
        if(!valid){observed[slot]=false;return slotOwner[slot];}
        unsigned owner=slotOwner[slot];
        if(known[0] && identity[0]==charId &&
           (!known[1]||identity[1]!=charId))owner=0u;
        else if(known[1] && identity[1]==charId &&
                (!known[0]||identity[0]!=charId))owner=1u;
        else if(!known[slot]){
            // Initial roster; prefer the native initial P2 point/bench order.
            owner=slot;
            if(known[1u-slot] && identity[1u-slot]==charId){
                // Same-character teams cannot be distinguished by ID alone;
                // retain physical-slot ownership until an additional tag cue exists.
                owner=slot;
            }
            identity[owner]=charId;known[owner]=true;
        }else if(known[0] && !known[1] && identity[0]!=charId){
            owner=1u;identity[1]=charId;known[1]=true;
        }else if(known[1] && !known[0] && identity[1]!=charId){
            owner=0u;identity[0]=charId;known[0]=true;
        }
        const bool changed=!observed[slot] || lastIdentity[slot]!=charId || slotOwner[slot]!=owner;
        lastIdentity[slot]=charId;observed[slot]=true;slotOwner[slot]=owner;
        if(changed)needsSlot[slot]=true;
        return owner;
    }
    bool takeSlot(unsigned slot,unsigned& dummy){
        if(slot>=2u||!observed[slot])return false;
        dummy=slotOwner[slot];
        if(!pending[dummy]&&!needsSlot[slot])return false;
        pending[dummy]=false;needsSlot[slot]=false;return true;
    }
};

} // namespace XM87105HP


#include <cstdint>
namespace XM87100Idle {
static constexpr unsigned MAX_HP=0x90u;
static constexpr unsigned IDLE_FRAMES=120u;
// A KO -> regenerate edge is independent of native fight phase.
// Preserve it even when a lethal hit has already left active combat.
struct DamageMode {
    bool lethal=false;
    bool observe(bool training,bool now){
        const bool resumed=training&&lethal&&!now;
        lethal=training&&now;
        return resumed;
    }
};
inline bool NeedsRoundRestore(unsigned phase,const unsigned (&hp)[4],const bool (&valid)[4]){
    if(phase==10u)return true;
    for(unsigned i=0;i<4;++i)
        if(valid[i] && static_cast<int16_t>(hp[i])<=0)return true;
    return false;
}
struct Fighter {
 unsigned frames=0,previousHp=MAX_HP,previousX=0,previousY=0;
 unsigned previousAction=0,previousContact=0;
 bool initialized=false,refilled=false;
 void reset(){frames=0;previousHp=MAX_HP;previousX=previousY=previousAction=previousContact=0;initialized=false;refilled=false;}
 // Only native action 0000 means verified standing neutral; movement, blocking,
 // attacks, aerial actions and recovery all interrupt the timer. Displacement
 // checks catch slide/drift while the action temporarily still says neutral.
 bool tick(bool ready,unsigned action,unsigned hp,unsigned x,unsigned y,bool contact,unsigned targetHp=MAX_HP){
  if(!ready||hp<1u||hp>MAX_HP){reset();return false;}
  bool moved=initialized&&(x!=previousX||y!=previousY);
  bool damaged=initialized&&hp<previousHp;
  const bool idle=action==0u&&!moved&&!contact&&!damaged;
  if(!idle){frames=0;refilled=false;}
  else if(!refilled&&frames<IDLE_FRAMES){++frames;}
  bool restore=idle&&!refilled&&frames==IDLE_FRAMES;
  if(restore){refilled=true;frames=0;}
  initialized=true;previousX=x;previousY=y;previousAction=action;
  previousHp=restore?targetHp:hp;
  return restore;
 }
};
struct State {
 Fighter fighters[2];
 unsigned lastPhase=0xffffffffu;
 bool enabled=false;
 void reset(){fighters[0].reset();fighters[1].reset();lastPhase=0xffffffffu;enabled=false;}
};

} // namespace XM87100Idle


// Recorded floor-entry transition 1C2A -> 1C34, with 1C34 -> 1C3E as
// fallback if entry was missed. The 87.102 KO capture observes this sequence
// in both lethal and ordinary knockdowns; ONLY a latched zero-HP fighter in
// Training / KO Enabled can initiate a snapshot reload.
namespace XM87105KO {
struct Detector {
    bool armed[2]={false,false};
    unsigned lastAction[2]={0xffffu,0xffffu};
    bool finished=false;
    void reset(){armed[0]=armed[1]=false;lastAction[0]=lastAction[1]=0xffffu;finished=false;}
    int observe(bool training,bool koEnabled,bool saved,unsigned phase,
                const unsigned hp[2],const unsigned action[2]){
        if(!training||!koEnabled||!saved){reset();return -1;}
        if(finished)return -1;
        int result=-1;
        for(unsigned i=0;i<2u;++i){
            // phase 08 is active combat; 0A is the real KO/round-ending phase.
            if((phase==8u||phase==10u) && hp[i]==0u)armed[i]=true;
            if(armed[i] && hp[i]==0u && phase==10u &&
                    ((lastAction[i]==0x1C2Au && action[i]==0x1C34u) ||
                     (lastAction[i]==0x1C34u && action[i]==0x1C3Eu)))
                result=(int)i;
            lastAction[i]=action[i];
        }
        if(result>=0)finished=true;
        return result;
    }
};

} // XM87105KO

