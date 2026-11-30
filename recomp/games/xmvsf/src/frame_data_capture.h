// Stage23 sampling port: original offensive collision evidence and per-object
// linked projectile identity. Read data ROM, never decrypted instruction ROM.
#pragma once
#include "frame_data_original.h"
#include "xmvsf.h"
#include "session.h"
namespace cps2recomp::xmvsf_frames {
// The guest Read method charges BusWait and touches CPU instrumentation.
 // Observations must never change emulated timing. These are the verified
 // guest-order data ROM and RAM views, not opcode bytes or timed bus reads.
inline unsigned b(const M68K& c,unsigned a){
    if(a>=0xff0000u&&a<=0xffffffu&&c.ram)return c.ram[a-0xff0000u];
    if(a<c.romSize&&c.rom)return c.rom[a];
    return 0;
}
inline unsigned w(const M68K& c,unsigned a){return (b(c,a)<<8)|b(c,a+1);}
inline unsigned d(const M68K& c,unsigned a){return (w(c,a)<<16)|w(c,a+2);}
inline int s(M68K& c,unsigned a){return int16_t(w(c,a));}
inline bool live(Machine& m){return session::InSession()&&m.ram[0x5000]==8&&
    w(m.cpu,xmvsf::kGameStep)==xmvsf::kGameMatch&&b(m.cpu,xmvsf::kPlaying)!=0;}
inline bool enabled(){return FeatureOn("xmvsf_training_frame_data");}
inline void Before(Machine& m){
    if(RunningAhead())return;
    const bool setting=enabled(), combat=live(m);
    const bool on=setting&&combat;
    static int lastGate=-1;
    const int gate=(setting?1:0)|(combat?2:0);
    if(gate!=lastGate){
        lastGate=gate;
        if(setting||data.enabled)std::fprintf(stderr,"XMVSF FRAME GATE setting=%u combat=%u phase=%02X game=%04X playing=%u profile=%08X frame=%llu\n",unsigned(setting),unsigned(combat),m.ram[0x5000],w(m.cpu,xmvsf::kGameStep),b(m.cpu,xmvsf::kPlaying),d(m.cpu,0xffa014),static_cast<unsigned long long>(m.frame));
    }
    if(!on){if(data.enabled||data.inCombat)Reset(false);return;}
    if(!data.enabled||(lastFrame!=~uint64_t(0)&&m.frame<lastFrame)){
        Reset(true);
        std::fprintf(stderr,"XMVSF FRAME COLLECTOR READY frame=%llu\n",static_cast<unsigned long long>(m.frame));
    }
    data.beginCombat();
    for(int p=0;p<2;++p){
        const uint16_t now=m.players[p];
        data.direction(p,now&kUp,now&kDown,now&kLeft,now&kRight);
        const unsigned buttons[6]={kPunch1,kPunch2,kPunch3,kKick1,kKick2,kKick3};
        const uint16_t edge=now&~previous[p];
        for(unsigned i=0;i<6;++i)if(edge&buttons[i])data.press(p,0x80+i);
        previous[p]=now;
    }
}
// Original Stage23 high-bit rejection and 13-bit index, including the
// projectile zero-activity exception. Check ROM/RAM bounds before reads.
inline bool mapped(const M68K& c,unsigned a,unsigned size){
    return (a>=0x100u&&a<c.romSize&&size<=c.romSize-a)||
           (a>=0xff0000u&&a<=0xffffffu&&size<=0x1000000u-a);
}
inline XM30Hit attack(M68K& c,unsigned base,bool projectile,int left,int top){
    XM30Hit out{};
    if(!mapped(c,base,0xb3)||(!projectile&&!b(c,base))||!b(c,base+0x82))return out;
    const unsigned table=d(c,base+0x6c);
    if(!mapped(c,table,8))return out;
    for(unsigned entry:{0x70u,0x72u}){
        const unsigned id=w(c,base+entry);
        if(!id||(id&0x8000))continue;
        const unsigned ptr=table+((id&0x1fff)<<3);
        if(ptr<table||!mapped(c,ptr,8))continue;
        const int rx=w(c,ptr+2),ry=w(c,ptr+6);
        if(rx<=0||ry<=0||rx>320||ry>240)continue;
        const unsigned flip=b(c,base+0x4b);
        out.active=true;out.sourceBase=base;
        out.x=s(c,base+0xc)-left+s(c,ptr)*(flip&1?-1:1);
        out.y=s(c,base+0x10)-top-15+s(c,ptr+4)*(flip&2?-1:1);
        break;
    }
    return out;
}
inline void After(Machine& m){
    if(RunningAhead()||!data.enabled)return;
    if(!live(m)){Reset(false);return;}
    if(lastFrame==m.frame)return;
    lastFrame=m.frame;
    auto& c=m.cpu;
    const int offsets[16]={-0x2cc0,-0x2dc0,-0x2dc0,-0x2d40,-0x2dc0,-0x2dc0,-0x2cc0,-0x2dc0,
        -0x2d40,-0x2d40,-0x2dc0,-0x2dc0,-0x2dc0,-0x2dc0,-0x2dc0,-0x2dc0};
    const unsigned screen=0xff8000+offsets[b(c,0xff5113)&15u];
    const int left=s(c,screen+0xc)+0x40,top=s(c,screen+0x10);
    XM30Sample samples[2]{};
    XM41ActorSample actors[2]{};
    for(int p=0;p<2;++p){
        // Europe recomp records swap CONTENTS on tag, as traced in tag.cpp.
        // Always sample the current point record; use the native roster pick
        // as the stable card owner identity (the Stage30 engine treats this
        // field as an opaque token). Do not read the reserve on pick 2.
        const unsigned point=xm30ActiveFighterBase(p,false),base=point;
        const unsigned owner=xm30ActiveFighterBase(p,(b(c,point+0x220)&1u)!=0);
        auto& actor=actors[p];auto& sample=samples[p];
        actor.sourceBase=owner;actor.valid=b(c,base)!=0;
        actor.action=b(c,base+0xa0);actor.nativeAction=w(c,base+0x60);
        actor.mode=w(c,base+0xa0);actor.attackPhase=b(c,base+0x64);
        actor.nativeStep=w(c,base+8);actor.hitStop=b(c,base+0x85);
        actor.animPtr=d(c,base+0x34);actor.animTimer=w(c,base+0x3e);
        actor.health=b(c,base+0x211);actor.combo=b(c,point+0x110);actor.comboKnown=true;
        sample.melee=attack(c,base,false,left,top);
        if(sample.melee.active)sample.melee.sourceBase=owner;
        for(unsigned i=1;i<=12;++i){
            const unsigned obj=d(c,0xffe3d8u+unsigned(p)*0x150u-i*4u);
            if(obj<0xff5000u||obj>0xffff00u)break;
            const int n=sample.projectileCount++;
            sample.projectileBases[n]=obj;sample.projectileX[n]=s(c,obj+0xc);
            sample.projectileY[n]=s(c,obj+0x10);
            sample.projectileHits[n]=attack(c,obj,true,left,top);
            if(!sample.projectile.active&&sample.projectileHits[n].active)
                sample.projectile=sample.projectileHits[n];
        }
    }
    const auto before=data.eventsCreated;
    data.onFrame(samples[0],samples[1],actors[0],actors[1]);
    if(std::getenv("XMVSF_FRAME_DATA_TRACE")&&(data.wallFrame[0]<=1u||data.wallFrame[0]%300u==0u))
        std::fprintf(stderr,"XMVSF FRAME SAMPLE frame=%llu clocks=%llu/%llu wall=%llu/%llu cards=%d P1=%04X/%04X P2=%04X/%04X\n",static_cast<unsigned long long>(m.frame),data.playerFrame[0],data.playerFrame[1],data.wallFrame[0],data.wallFrame[1],data.count,actors[0].nativeAction,actors[0].mode,actors[1].nativeAction,actors[1].mode);
    if(std::getenv("XMVSF_FRAME_DATA_TRACE")&&before!=data.eventsCreated&&data.count){
        const auto& e=data.history[data.count-1];
        std::fprintf(stderr,"XMVSF FRAME CARD frame=%llu P%d startup=%d family=%02X source=%d native=%llu wall=%llu\n",
            static_cast<unsigned long long>(m.frame),e.player+1,e.startup,e.attackFamily,e.source,
            data.playerFrame[e.player],data.wallFrame[e.player]);
    }
}
}
