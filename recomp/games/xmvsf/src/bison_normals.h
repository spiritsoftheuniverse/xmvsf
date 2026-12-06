#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>

namespace cps2recomp::xmvsf_bison_normals {
inline unsigned w(const uint8_t* r,unsigned p){return unsigned(r[p])*256+r[p+1];}
inline uint32_t l(const uint8_t* r,unsigned p){return (uint32_t(w(r,p))<<16)|w(r,p+2);}
inline void sw(uint8_t* r,unsigned p,unsigned v){r[p]=uint8_t(v>>8);r[p+1]=uint8_t(v);}
inline void sl(uint8_t* r,unsigned p,uint32_t v){sw(r,p,v>>16);sw(r,p+2,v);}
constexpr unsigned Bison=0x1c;
constexpr unsigned actor(unsigned side){return 0x4000+side*0x400;}

// Capture 20261205-181808: Bison 1204 @ E55DC (hit 48) then
// E55EC (hit 18). The latter's ordinary victim reaction is
// 1C04 / 0030, unlike Magneto's 1C04 / 0230 first kick.
// Select the native pop-up initializer before hitstop expires.
// Don't copy donor HP, stun, attacker identity, hitbox, animation,
// position, or dizzy reaction.
inline bool secondHK(const uint8_t* r,unsigned p){
    return w(r,p+0x52)==Bison&&w(r,p+6)==0&&
        w(r,p+0x60)==0x1204&&r[p+0xa0]==0x28&&
        w(r,p+0x70)==0x18&&l(r,p+0x34)==0x0e55ec&&
        (r[p+0x64]&0x80)&&w(r,p+0x10)>=w(r,p+0x254);
}
inline bool verticalReaction(uint8_t* r,unsigned p,unsigned v,unsigned oldStop){
    // Training HP can be pinned at one forever. Fresh native hitstop
    // plus reaction source/substate proves contact even at the HP floor.
    if(!secondHK(r,p)||r[v+0x85]<=oldStop||w(r,v+0x210)==0||
       w(r,v+6)!=0x0c||w(r,v+8)!=0||r[v+0x85]==0||
       (l(r,v+0x88)&0xffffff)!=(0xff0000|p)||
       w(r,v+0x60)!=0x1c04||w(r,v+0xe0)!=0x0030||
       w(r,v+0x10)!=w(r,v+0x254))return false;
    // Match the donor's pending hit-reaction fields (1199/1307/1392).
    // The native victim step selects its own 1C20 animation and
    // computes the initial upward trajectory after hitstop.
    sw(r,v+0xe0,0x0230);
    sw(r,v+0xa4,0x0400);
    sw(r,v+0xac,0x1e00);
    sw(r,v+0xec,0xfff4); // -12 native initial Y, between donor -8 and Bison HP -16
    sw(r,v+0x126,0x000e);
    sw(r,v+0x128,0);
    sl(r,v+0x12a,0xfffed000);
    sl(r,v+0x14,0);sl(r,v+0x18,0);sl(r,v+0x1c,0);sl(r,v+0x20,0x6000);
    return true;
}

inline int normalIndex(unsigned action){
    const unsigned group=action&0xff00,off=action&255;
    if((group!=0x1800&&group!=0x1a00)||off>4||(off&1))return -1;
    return int(off/2+(group==0x1a00?3:0));
}
inline bool liveAir(const uint8_t* r,unsigned p){
    return w(r,p+0x52)==Bison&&w(r,p)&&r[p+3]&&w(r,p+6)==0&&
           w(r,p+0x10)<w(r,p+0x254);
}
inline bool sjNormal(const uint8_t* r,unsigned p){
    return liveAir(r,p)&&r[p+0xa0]==0x28&&r[p+0xaa]!=0&&normalIndex(w(r,p+0x60))>=0;
}
// latest(10).xmr: native pending hit velocities, NOT the old
// in-flight velocity frozen during hitstop. +E8/+EC are 16.16
// initial X/Y; the victim initializer consumes them after hitstop.
// Keep damage, reaction class, animation, hitstop and gravity native.
struct AirImpulse {
    uint32_t x=0,y=0;
    unsigned flags=0,profile=0,reactionTime=0,descriptor=0,extension=0;
    bool valid=false;
};
// Measured Magneto ROM loop, latest(20261205-235007).xmr:
// 2875/2946/3020 MK, 2935/3009 rising LK, 2896/2967/3040
// directional LK, 2913/2986/3058 descending MP.
// The pending reaction descriptor and extension are native victim
// parameters, not guessed velocity adjustments. Preserve the
// original Bison move/hitbox, hitstop, damage and stun accounting.
inline AirImpulse romImpulse(unsigned action,bool downLK,bool /*facingRight*/){
    constexpr uint32_t up=0xfff8cd00u,down=0x0002ae00u;
    switch(action){
        case 0x1a00:
            if(downLK)return {0,down,0x021a,0x0210,0x0e00,0x020e,0,true};
            return {0,up,0x0200,0x0210,0x0e00,0x050e,0,true};
        case 0x1a02:
            return {0,up,0x0200,0x0220,0x1400,0x0514,0,true};
        case 0x1802:
            // Actual descending Magneto MP is a pop-up, not a slam.
            return {0,up,0x0200,0x02a0,0x1400,0x0514,0x0600,true};
        default:return {}; // no matching donor LP/HP/HK contacts
    }
}
inline bool airReaction(uint8_t* r,unsigned p,unsigned v,unsigned oldStop,bool downLK=false){
    if(w(r,p+0x52)!=Bison||!w(r,p)||w(r,p+6)||r[p+0xa0]!=0x28||
       !w(r,p+0x254)||!w(r,v+0x254)||
       (w(r,p+0x10)>=w(r,p+0x254)&&
        !(r[p+0xaa]&&w(r,p+0xa0)==0x2828))||
       w(r,v+0x10)>=w(r,v+0x254)||
       r[v+0x85]<=oldStop||w(r,v+6)!=0x0c||w(r,v+8)!=0||
       !w(r,v+0x210)||(l(r,v+0x88)&0xffffff)!=(0xff0000|p))return false;
    const unsigned action=w(r,p+0x60),reaction=w(r,v+0x60),profile=w(r,v+0xe0);
    // Exact ordinary airborne hit families only; never alter a dizzy,
    // flying-screen heavy, grounded target, throw, block or whiff.
    if(action==0x1a00){
        if(reaction!=0x1c14||profile!=0x0210)return false;
    }else if(action==0x1a02||action==0x1802){
        if(reaction!=0x1c16||(profile!=0x0220&&profile!=0x0226))return false;
    }else return false;
    const bool descending=int32_t(l(r,p+0x1c))>0;
    const auto impulse=romImpulse(action,downLK,(r[p+0x4b]&1)!=0);
    if(!impulse.valid)return false;
    // No continuously applied force; only this confirmed native contact.
    sw(r,v+0xac,impulse.reactionTime);
    sw(r,v+0xe0,impulse.profile);
    sw(r,v+0xe4,impulse.descriptor);
    sw(r,v+0xe6,impulse.extension);
    sw(r,v+0xe2,impulse.flags);
    sl(r,v+0xe8,impulse.x);
    sl(r,v+0xec,impulse.y);
    if(std::getenv("XMVSF_BISON_DASH_TRACE"))
        std::fprintf(stderr,"XMVSF BISON ROM HIT action=%04X downLK=%u descending=%u attackerVY=%08X pendingVX=%08X pendingVY=%08X\n",
                     action,unsigned(downLK),unsigned(descending),unsigned(l(r,p+0x1c)),unsigned(impulse.x),unsigned(impulse.y));
    return true;
}
// The engine reads the box table as signed center X, half width,
// signed center Y, half height (8-byte records). At runtime, widen
// only active Bison j.LK 001F and j.MK 0020. The actual collision
// bus and debug box reader see the same doubled radius. Never
// modify the source ROM or the record's center, hurtboxes or throw
// range. These exact addresses are verified in latest(235652).
constexpr unsigned kBisonBoxTable=0x35d000u;
constexpr unsigned kLKWidth=kBisonBoxTable+0x1f*8+2;
constexpr unsigned kMKHeight=kBisonBoxTable+0x20*8+6;
inline unsigned airBoxWord(const uint8_t* r,unsigned address,unsigned value){
    if(address!=kLKWidth&&address!=kMKHeight)return value;
    const unsigned id=address==kLKWidth?0x1f:0x20;
    const unsigned action=address==kLKWidth?0x1a00:0x1a02;
    bool active=false;
    for(unsigned s=0;s<2;++s){
        const unsigned p=actor(s);
        if(!w(r,p)||l(r,p+0x6c)!=kBisonBoxTable)continue;
        // If the same record is serving as a hurt/throw box or a
        // different move on either point fighter, refuse to alter it.
        for(unsigned o=0x74;o<=0x7c;o+=2)
            if((w(r,p+o)&0x1fff)==id)return value;
        for(unsigned o=0x70;o<=0x72;o+=2){
            const unsigned box=w(r,p+o);
            if((box&0x1fff)!=id)continue;
            if((box&0x8000)||w(r,p+0x52)!=Bison||
               w(r,p+0x60)!=action||r[p+0xa0]!=0x28||
               w(r,p+6)||!r[p+0x82])return value;
            active=true;
        }
    }
    if(!active)return value;
    return value<=0x3fff?value*2:0x7fff;
}
inline bool dashActive(const uint8_t* r,unsigned p){
    return liveAir(r,p)&&r[p+0xa0]==0x3c&&(w(r,p+0x60)&0xff00)==0x3600&&
           w(r,p+0x4e)<=24;
}
inline unsigned bitFor(int i){return i>=0&&i<6?1u<<unsigned(i):0;}
// The routed SDL attack bits are contiguous 0x10..0x200,
// but the guest's native normal-used mask has a gap before LK.
// Native LK/MK are 0100/0200, not 0080/0100. A wrong F8
// leaves the native chain recognizer in an inconsistent state.
constexpr unsigned nativeNormalMask(int i){
    return i>=0&&i<3?0x10u<<i:i>=3&&i<6?0x100u<<(i-3):0u;
}
// CC/CE contain native accumulated/queued normal input, independently
// of the current D0 word. latest(001909): CE=0200 survived MK ->
// dash -> LK all the way to the zero-input ghost MK at 7553.
// The host owns explicit normal arbitration, not old native edges.
inline void clearNormalQueue(uint8_t* r,unsigned p){
    for(unsigned at=0xcc;at<=0xd0;at+=2)
        sw(r,p+at,w(r,p+at)&0x000fu);
}
inline int choose(unsigned mask){
    // Strongest new normal wins, like the native simultaneous-input priority.
    for(int i=5;i>=0;--i)if(mask&bitFor(i))return i;
    return -1;
}
inline bool span(unsigned n,unsigned p,unsigned bytes){return p<=n&&bytes<=n-p;}
// Start the original Bison normal from its native action table. This
// explicitly opens the normal cancel rather than guessing a style byte.
// Exact observed first-frame layout from 3097/3116/3463/3490/3732;
// actual hit resolution, animation stepping, motion and recovery stay native.
inline bool startNormal(uint8_t* r,unsigned p,const uint8_t* rom,unsigned n,int i,bool fromDash){
    if(!rom||!liveAir(r,p)||r[p+0x85]||i<0||i>=6||
       !(fromDash?dashActive(r,p):sjNormal(r,p)))return false;
    const unsigned group=i<3?0x18:0x1a,selector=unsigned(i%3)*2;
    if(!span(n,0x08a918+Bison*2,4))return false;
    const unsigned table=l(rom,0x08a918+Bison*2);
    if(!table||!span(n,table,group+2))return false;
    const unsigned off=w(rom,table+group);
    if(!off||!span(n,table+off,selector+2))return false;
    const unsigned section=table+off,entry=w(rom,section+selector);
    if(!entry||!span(n,section+entry,32))return false;
    const unsigned frame=section+entry;
    constexpr unsigned observed[]={0xe5908,0xe595c,0xe59c0,0xe5a14,0xe5a78,0};
    if((observed[i]&&frame!=observed[i])||w(rom,frame+4)!=0x28)return false;
    const unsigned boxBase=l(r,p+0x68),boxIndex=w(rom,frame+14);
    if(!span(n,boxBase,16)||boxIndex>(n-boxBase-16)/16)return false;
    const unsigned box=boxBase+boxIndex*16;
    // Preserve +14..+20 (including downward velocity), position and
    // superjump/air-dash use flags. No synthetic hit or opponent mutation.
    sl(r,p+0x34,frame);sl(r,p+0x38,frame+16);
    sw(r,p+0x3c,w(rom,frame));sw(r,p+0x3e,w(rom,frame+2));
    sl(r,p+0x40,l(rom,frame+4));sl(r,p+0x62,l(rom,frame+8));
    sw(r,p+0x66,w(rom,frame+12));
    for(unsigned j=0;j<16;j+=4)sl(r,p+0x70+j,l(rom,box+j));
    sw(r,p+0x60,(group<<8)|selector);sw(r,p+8,0);
    sw(r,p+0x80,(0x0c+unsigned(i))<<8);
    // Fresh native normal entry clears the prior move's contact latch.
    // 6507/6664 retained 8000, while native 3097/3116/6830 and
    // Magneto 1438/1496 enter with 0000. Do not touch victim flags.
    sw(r,p+0x84,0);
    sw(r,p+0xf8,nativeNormalMask(i));
    // The host has already consumed the actual normal edge. Do not
    // let native pending buttons from the preceding move trigger a
    // second attack. Preserve directional bits; fresh routed attacks
    // still reach the native handler on subsequent frames.
    clearNormalQueue(r,p);
    sw(r,p+0xa0,fromDash?0x283c:0x2828);
    const unsigned kind=i<3?0x0400:0x0402;
    sw(r,p+0xa4,kind);sw(r,p+0xa6,0x0401+unsigned(i%3));
    sw(r,p+0xa8,0x0600);sw(r,p+0xd2,0x0090);
    return true;
}
// Native Bison launcher superjump entry observed at 6476/6632/6795.
// Only call after a confirmed second-HK pop, on the first unpaused
// tick with Up buffered. No forced opponent motion or position writes.
inline bool startLauncherSJ(uint8_t* r,unsigned p,const uint8_t* rom,unsigned n){
    if(!rom||!secondHK(r,p)||r[p+0x85]||!r[p+3]||
       w(r,p+0x10)!=w(r,p+0x254))return false;
    if(!span(n,0x08a918+Bison*2,4))return false;
    const unsigned table=l(rom,0x08a918+Bison*2);
    if(!table||!span(n,table,4))return false;
    const unsigned off=w(rom,table+2);
    if(!off||!span(n,table+off,0x0e))return false;
    const unsigned section=table+off,entry=w(rom,section+0x0c);
    if(!entry||!span(n,section+entry,32))return false;
    const unsigned frame=section+entry;
    if(frame!=0x0e5174||w(rom,frame+4)!=0x28||w(rom,frame+6)!=0x1276)return false;
    const unsigned boxBase=l(r,p+0x68),boxIndex=w(rom,frame+14);
    if(!span(n,boxBase,16)||boxIndex>(n-boxBase-16)/16)return false;
    const unsigned box=boxBase+boxIndex*16;
    sl(r,p+0x34,frame);sl(r,p+0x38,frame+16);
    sw(r,p+0x3c,w(rom,frame));sw(r,p+0x3e,w(rom,frame+2));
    sl(r,p+0x40,l(rom,frame+4));sl(r,p+0x62,l(rom,frame+8));
    sw(r,p+0x66,w(rom,frame+12));
    for(unsigned j=0;j<16;j+=4)sl(r,p+0x70+j,l(rom,box+j));
    sw(r,p+0x60,0x020c);sw(r,p+8,0);
    sl(r,p+0x14,0);sl(r,p+0x18,0);
    sl(r,p+0x1c,0xfff00000);sl(r,p+0x20,0x00005f00);
    sw(r,p+0xa0,0x1a28);
    sw(r,p+0xa2,0xff00|(r[p+0x4b]&1));
    sw(r,p+0xa8,0);r[p+0xaa]=1;
    sw(r,p+0xd2,0x0080);sw(r,p+0xf8,0);
    sw(r,p+0x100,0);sw(r,p+0x130,0);
    return true;
}
struct LauncherCancel {
    bool armed=false,up=false;
};
struct Lane {
    unsigned lastAction=0,lastMode=0,previous=0,blocked=0,spent=0,pending=0;
    bool connected=false;
    void observe(const uint8_t* r,unsigned p){
        if(!liveAir(r,p)){*this=Lane{};return;}
        const unsigned a=w(r,p+0x60),mode=r[p+0xa0];
        if(mode==0x3c&&lastMode!=0x3c){spent=0;pending=0;connected=false;}
        if(a!=lastAction||mode!=lastMode){
            connected=false;pending=0;
            if(sjNormal(r,p))spent|=bitFor(normalIndex(a));
        }
        lastAction=a;lastMode=mode;
    }
};
struct LegacyFrame {
    Lane lanes[2]{};
    unsigned ids[2]{},stop[2]{};
    bool live=false;
};
// Previous save-state layout, before directional LK command history.
struct LegacyFrame2 {
    Lane lanes[2]{};
    unsigned ids[2]{},stop[2]{};
    bool live=false;
    LauncherCancel launcher[2]{};
};
// The ordinary and directional kick share Bison's 1A00 animation.
// Snapshot the actual input edge, not fall speed or stick at impact.
// Pending command survives hitstop and a released direction.
struct LKCommand {
    unsigned previous=0,age=0;
    bool queued=false,queuedDown=false,active=false,down=false;
    static bool isLK(const uint8_t* r,unsigned p){
        return w(r,p+0x52)==Bison&&w(r,p)&&w(r,p+6)==0&&
               w(r,p+0x60)==0x1a00&&r[p+0xa0]==0x28;
    }
    void observe(const uint8_t* r,unsigned p){
        const bool now=isLK(r,p);
        if(now&&!active){
            down=queued&&queuedDown;
            queued=false;age=0;
        }else if(!now)down=false;
        active=now;
        if(!liveAir(r,p)&&!now){
            queued=false;age=0;
        }
    }
    void sample(const uint8_t* r,unsigned p,unsigned raw){
        if(w(r,p+0x52)!=Bison||!w(r,p)||w(r,p+6)){*this=LKCommand{};return;}
        observe(r,p);
        if(queued&&!r[p+0x85]&&++age>8){queued=false;age=0;}
        if(liveAir(r,p)&&(raw&0x80)&&!(previous&0x80)){
            queued=true;queuedDown=(raw&4)!=0;age=0;
        }
        previous=raw;
    }
    void explicitEntry(){
        active=true;down=queued&&queuedDown;queued=false;age=0;
    }
};
struct Frame {
    Lane lanes[2]{};
    unsigned ids[2]{},stop[2]{};
    bool live=false;
    LauncherCancel launcher[2]{};
    LKCommand lk[2]{};
    bool chainReady(const uint8_t* r,unsigned side) const{
        return sjNormal(r,actor(side))&&lanes[side].connected&&
               lanes[side].lastAction==w(r,actor(side)+0x60);
    }
    void before(uint8_t* r,const uint8_t* rom,unsigned n,uint16_t& p1,uint16_t& p2,bool enabled){
        if(!enabled||!r){*this=Frame{};return;}
        live=true;
        uint16_t* inputs[]={&p1,&p2};
        for(unsigned s=0;s<2;++s){
            const unsigned p=actor(s);
            ids[s]=w(r,p+0x52);stop[s]=r[p+0x85];
            auto& a=lanes[s];a.observe(r,p);
            lk[s].sample(r,p,*inputs[s]);
            auto& j=launcher[s];
            if(j.armed){
                if(!secondHK(r,p)||!r[p+3])j={};
                else {
                    if(*inputs[s]&8)j.up=true;
                    if(j.up&&!r[p+0x85]&&startLauncherSJ(r,p,rom,n)){
                        j={};
                        if(std::getenv("XMVSF_BISON_DASH_TRACE"))
                            std::fprintf(stderr,"XMVSF BISON HK IMMEDIATE SJ side=%u\n",s+1);
                        continue;
                    }
                }
            }
            if(!liveAir(r,p))continue;
            const unsigned raw=*inputs[s],fresh=((raw&~a.previous)>>4)&63;
            a.previous=raw;a.blocked&=raw;
            *inputs[s]=uint16_t(raw&~a.blocked);
            const bool fromDash=dashActive(r,p);
            const bool inSeries=sjNormal(r,p);
            const bool chain=inSeries&&a.connected;
            // PPP is owned exclusively by the dash recognizer.
            if((raw&0x70)==0x70)continue;
            if(!fromDash&&!inSeries)continue;
            const unsigned candidates=fresh&~a.spent;
            // Record the next distinct normal even if the current
            // normal has not connected yet. An early MK edge must
            // survive into LK hitstop, not be discarded at startup.
            if(candidates)a.pending=bitFor(choose(candidates));
            // If a real new normal is queued, own its dispatch rather
            // than also feeding the edge to the native chain buffer.
            if(a.pending){
                a.blocked|=raw&(a.pending<<4);
                *inputs[s]=uint16_t(raw&~a.blocked);
            }
            // During host-owned airborne normals/dashes, no stale
            // native button queue may start a different normal. Keep
            // directional history and current stick inputs intact.
            clearNormalQueue(r,p);
            if(!a.pending||r[p+0x85]||(!fromDash&&!chain))continue;
            const int i=choose(a.pending&~a.spent);
            if(i>=0&&startNormal(r,p,rom,n,i,fromDash)){
                if(i==3)lk[s].explicitEntry();
                else {lk[s].queued=false;lk[s].observe(r,p);}
                a.spent|=bitFor(i);a.blocked|=raw&(bitFor(i)<<4);
                *inputs[s]=uint16_t(raw&~a.blocked);
                a.connected=false;a.pending=0;
                a.lastMode=r[p+0xa0];a.lastAction=w(r,p+0x60);
                if(std::getenv("XMVSF_BISON_DASH_TRACE"))
                    std::fprintf(stderr,"XMVSF BISON %s side=%u action=%04X\n",
                        fromDash?"DASH_NORMAL_CANCEL":"SJ_CHAIN",s+1,a.lastAction);
            }
        }
    }
    void after(uint8_t* r){
        if(!live||!r)return;
        for(unsigned s=0;s<2;++s){
            const unsigned p=actor(s),v=actor(s^1);
            auto& a=lanes[s];a.observe(r,p);
            if(ids[s]!=Bison||w(r,v+0x52)!=ids[s^1])continue;
            if(verticalReaction(r,p,v,stop[s^1])){
                launcher[s]={true,false};
                if(std::getenv("XMVSF_BISON_DASH_TRACE"))
                    std::fprintf(stderr,"XMVSF BISON STANDING HK SECOND POP side=%u profile=0230 vy=-12\n",s+1);
            }
            lk[s].observe(r,p);
            airReaction(r,p,v,stop[s^1],lk[s].active&&lk[s].down);
            if(sjNormal(r,p)&&r[v+0x85]>stop[s^1]&&w(r,v+6)==0x0c&&
               (l(r,v+0x88)&0xffffff)==(0xff0000|p))a.connected=true;
        }
        live=false;
    }
};
static_assert(std::is_trivially_copyable_v<Frame>);
} // namespace cps2recomp::xmvsf_bison_normals
