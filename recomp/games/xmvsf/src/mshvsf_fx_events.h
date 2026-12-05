// Host-only event observer. Never writes guest RAM, ROM, or clock.
// Included by the XMVSF game hooks and the SDL3 frontend.
#pragma once
#include "xmvsf.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace cps2recomp::xmvsf_fx {
enum class Kind { None, Light, Medium, Heavy, SpecialPunch, SpecialKick, HyperHit, Charge };
struct Event { Kind kind=Kind::None; int x=0,y=0; uint64_t birth=0; bool flip=false; };
struct Actor { unsigned family=0,action=0,buttons=0,character=0,stock=0; };
struct Projectile { uint32_t address=0; unsigned side=0; Kind kind=Kind::None; };
inline bool enabled=false, armed=false;
inline bool Trace(){static const bool on=std::getenv("XMVSF_MSHVSF_FX_TRACE")!=nullptr;return on;}
inline uint64_t lastFrame=0;
inline std::array<Actor,2> before{}, previous{};
inline std::array<unsigned,2> held{}, edge{}, edgeAge{99,99};
inline std::vector<Projectile> projectiles;
inline std::vector<Event> pending, live;
inline void Reset(){
    armed=false;lastFrame=0;before={};previous={};held={};edge={};edgeAge={99,99};
    projectiles.clear();pending.clear();live.clear();
}
inline void Enable(bool on){if(enabled!=on){Reset();enabled=on;}}
inline bool Combat(){
    return Ram8(xmvsf::kFight)==xmvsf::kFighting && Ram8(xmvsf::kPlaying)!=0 &&
           Ram16(xmvsf::kGameStep)==xmvsf::kGameMatch;
}
inline unsigned Family(uint32_t p){
    if(!Ram8(p))return 0;
    unsigned mode=Ram8(p+0xa0),act=Ram8(p+0x60);
    if(mode==0x28)return 0x28;
    if(mode==0x2a||(Ram8(p+0x64)&0x80))
        if(act==0x2c||act==0x2e)return act;
    return 0;
}
inline Kind Classify(unsigned family,unsigned action,unsigned buttons){
    if(family==0x2e)return Kind::HyperHit;
    if(family==0x2c){
        const bool punch=(buttons&7)!=0,kick=(buttons&56)!=0;
        if(punch==kick)return Kind::None; // unknown or mixed; don't invent a label
        return kick?Kind::SpecialKick:Kind::SpecialPunch;
    }
    if(family!=0x28)return Kind::None;
    unsigned group=action&0xfff0u, suffix=action&15u;
    if(group!=0x1000&&group!=0x1200&&group!=0x1400&&group!=0x1600&&group!=0x1800&&group!=0x1a00)return Kind::None;
    // Ground normals have separate punch/kick action groups. For air
    // normals, captured move-entry buttons disambiguate shared slots.
    if((group==0x1800||group==0x1a00) && buttons && !(buttons&(buttons-1))){
        if(buttons&9)return Kind::Light;
        if(buttons&18)return Kind::Medium;
        if(buttons&36)return Kind::Heavy;
    }
    if(suffix==0||suffix==6)return Kind::Light;
    if(suffix==2||suffix==8)return Kind::Medium;
    if(suffix==4||suffix==10)return Kind::Heavy;
    return Kind::None;
}
inline Actor Sample(unsigned s,const Actor& old){
    const auto p=xmvsf::Player(s);
    Actor a{Family(p),Ram16(p+0x60),0,Ram16(p+xmvsf::kCharacter),Ram8(p+xmvsf::kGaugeLevel)};
    if(a.family && a.family==old.family && a.character==old.character &&
       (a.family!=0x28||a.action==old.action))a.buttons=old.buttons;
    else if(a.family && edgeAge[s]<=8)a.buttons=edge[s];
    return a;
}
inline bool ProjectileInList(unsigned side,uint32_t source){
    for(unsigned i=1;i<=32;++i){
        auto q=Ram32(xmvsf::kThrownList+side*xmvsf::kThrownListSpace-i*4)&0xffffffu;
        if(q<0xff5000u||q>=0xffff00u)break;
        if(q==source)return true;
    }
    return false;
}
inline void ObserveProjectiles(const std::array<Actor,2>& actors){
    projectiles.erase(std::remove_if(projectiles.begin(),projectiles.end(),[](const Projectile& q){
        return !ProjectileInList(q.side,q.address);
    }),projectiles.end());
    for(unsigned s=0;s<2;++s)for(unsigned i=1;i<=32;++i){
        auto q=Ram32(xmvsf::kThrownList+s*xmvsf::kThrownListSpace-i*4)&0xffffffu;
        if(q<0xff5000u||q>=0xffff00u)break;
        if(std::any_of(projectiles.begin(),projectiles.end(),[&](const Projectile& v){return v.address==q;}))continue;
        auto kind=Classify(actors[s].family,actors[s].action,actors[s].buttons);
        if(actors[s].family==0x2c&&kind==Kind::None)kind=Kind::SpecialPunch; // projectile uses non-kick special family
        projectiles.push_back({q,s,kind});
    }
}
inline void Begin(Machine& m){
    if(!enabled||RunningAhead())return;
    if(!Combat()){Reset();return;}
    if(lastFrame&&(m.frame<lastFrame||m.frame>lastFrame+1))Reset();
    pending.clear();armed=true;
    for(unsigned s=0;s<2;++s){
        const unsigned b=(m.players[s]>>4)&63u,newPress=b&~held[s];held[s]=b;
        if(newPress){edge[s]=newPress;edgeAge[s]=0;}else if(edgeAge[s]<99)++edgeAge[s];
        before[s]=Sample(s,previous[s]);
    }
    ObserveProjectiles(before);
}
struct Box { int l=0,t=0,r=0,b=0; };
inline bool ReadBox(M68K& c,uint32_t p,unsigned index,bool attack,Box& out){
    const unsigned id=Ram16(p+index);
    if(!(id&0x1fff)||(attack&&(id&0x8000)))return false;
    const uint32_t table=Ram32(p+xmvsf::kBoxTable)&0xffffffu;
    const uint32_t addr=table+(id&0x1fff)*8u;
    if(!table||addr+7>=c.romSize)return false;
    const int w=c.Read(addr+2,1),h=c.Read(addr+6,1);
    if(w<=0||h<=0||w>512||h>512)return false;
    const int dx=static_cast<int16_t>(c.Read(addr,1)),dy=static_cast<int16_t>(c.Read(addr+4,1));
    const unsigned flip=Ram8(p+xmvsf::kFlip);
    const int x=static_cast<int16_t>(Ram16(p+xmvsf::kX))+((flip&1)?-dx:dx);
    const int y=static_cast<int16_t>(Ram16(p+xmvsf::kY))+((flip&2)?-dy:dy);
    out={x-w,y-h,x+w,y+h};return true;
}
inline bool ContactPoint(M68K& c,uint32_t attacker,uint32_t victim,int& x,int& y){
    int best=0;
    for(unsigned a=0;a<2;++a){
        Box hit;if(!ReadBox(c,attacker,xmvsf::kAttackBoxes+a*2,true,hit))continue;
        for(unsigned h=0;h<4;++h){
            Box hurt;if(!ReadBox(c,victim,xmvsf::kHurtBoxes+h*2,false,hurt))continue;
            const int l=std::max(hit.l,hurt.l),t=std::max(hit.t,hurt.t);
            const int r=std::min(hit.r,hurt.r),b=std::min(hit.b,hurt.b);
            if(r<=l||b<=t)continue;
            const int area=(r-l)*(b-t);
            if(area>best){best=area;x=(l+r)/2;y=(t+b)/2;}
        }
    }
    return best!=0;
}
inline void Damage(M68K& c,uint32_t victim,int amount){
    if(!enabled||!armed||RunningAhead()||!Combat()||amount<=0)return;
    const int side=xmvsf::SideOf(victim);if(side<0)return;
    // Guard has no kept art. Preserve the native guard effect, including chip.
    const unsigned reaction=Ram8(victim+xmvsf::kAction);
    if(reaction==xmvsf::kActionGuard||reaction==xmvsf::kActionCrouchGuard)return;
    const unsigned owner=1u-static_cast<unsigned>(side);
    uint32_t source=Ram32(victim+0x88)&0xffffffu;
    Kind kind=Kind::None;
    if(xmvsf::SideOf(source)==int(owner)){
        const auto a=Sample(owner,before[owner]);
        kind=Classify(Family(source),Ram16(source+0x60),a.buttons);
    }else if(source>=0xff5000u&&source<0xffff00u&&ProjectileInList(owner,source)){
        for(const auto& p:projectiles)if(p.address==source&&p.side==owner){kind=p.kind;break;}
        if(kind==Kind::None){
            const auto a=Sample(owner,before[owner]);
            if(a.family==0x2e)kind=Kind::HyperHit;
            else if(a.family==0x2c)kind=Kind::SpecialPunch;
        }
    }else{
        // Source pointer can be absent at the damage instruction. Only
        // accept the opposing actor if its actual native boxes intersect.
        source=xmvsf::Player(owner);
        const auto a=Sample(owner,before[owner]);
        kind=Classify(a.family,a.action,a.buttons);
    }
    if(kind==Kind::None){if(Trace())std::fprintf(stderr,"MSHVSF FX SKIP unclassified source=%06x victim=%06x damage=%d\n",source,victim,amount);return;}
    int x,y;if(!ContactPoint(c,source,victim,x,y)){if(Trace())std::fprintf(stderr,"MSHVSF FX SKIP no-box-overlap kind=%d source=%06x victim=%06x\n",int(kind),source,victim);return;}
    const bool flip=(Ram8(source+xmvsf::kFlip)&1)==0;
    for(const auto& e:pending)if(e.kind==kind&&e.x==x&&e.y==y)return;
    if(pending.size()<32)pending.push_back({kind,x,y,0,flip});
}
inline void End(Machine& m){
    if(!enabled||RunningAhead()||!armed)return;
    armed=false;
    if(!Combat()){Reset();return;}
    for(unsigned s=0;s<2;++s){
        const auto a=Sample(s,before[s]);const auto p=xmvsf::Player(s);
        // Observe real gauge spend before the host training refill.
        // An already-running super's internal steps do not restart it.
        if(a.family==0x2e&&a.stock<before[s].stock){
            pending.push_back({Kind::Charge,static_cast<int16_t>(Ram16(p+xmvsf::kX)),
                static_cast<int16_t>(Ram16(p+xmvsf::kY))-56,0,(Ram8(p+xmvsf::kFlip)&1)==0});
        }
        previous[s]=a;
    }
    ObserveProjectiles(previous);
    lastFrame=m.frame;
    live.erase(std::remove_if(live.begin(),live.end(),[&](const Event& e){
        return m.frame<e.birth||m.frame-e.birth>=36;
    }),live.end());
    for(auto e:pending){e.birth=m.frame;if(live.size()<128){live.push_back(e);if(Trace())std::fprintf(stderr,"MSHVSF FX EVENT frame=%llu kind=%d world=%d,%d flip=%d\n",static_cast<unsigned long long>(e.birth),int(e.kind),e.x,e.y,int(e.flip));}}
    pending.clear();
}
} // namespace cps2recomp::xmvsf_fx
