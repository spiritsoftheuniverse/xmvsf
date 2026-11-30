#include "../../recomp/games/xmvsf/src/training_shortcuts.h"
#include <array>
#include <cassert>
#include <cstdio>
int main(){
    using namespace cps2recomp::xmvsf_training;
    std::array<uint8_t,65536> ram{};
    auto* r=ram.data();
    r[0x5000]=8;r[0x4000]=r[0x4400]=1;
    sd(r,0xa014,0xff4000);
    sd(r,0x400c,0x01001234);sd(r,0x440c,0x02005678);
    r[0x404b]=0x80;r[0x444b]=0x41;
    constexpr uint16_t start=0x1000,left=2,right=1;
    uint16_t players[2]={uint16_t(start|right),0};
    Position pos;
    pos.Before(r,players,true,start,left,right);
    assert(!(players[0]&start));
    pos.After(r,true);
    assert(d(r,0x400c)==0x02005678&&d(r,0x440c)==0x01001234);
    assert(r[0x404b]==0x81&&r[0x444b]==0x40);
    auto held=ram;
    players[0]=start|left;
    pos.Before(r,players,true,start,left,right);pos.After(r,true);
    assert(ram==held); // require Start release
    players[0]=0;pos.Before(r,players,true,start,left,right);pos.After(r,true);
    players[0]=start|left;pos.Before(r,players,true,start,left,right);pos.After(r,true);
    assert(d(r,0x400c)==0x01001234&&d(r,0x440c)==0x02005678);
    auto stock=ram;players[0]=start|right;
    pos.Before(r,players,false,start,left,right);pos.After(r,false);
    assert(ram==stock&&players[0]==(start|right));
    XM87105HP::State hp;hp.seeCombat(true);
    hp.tick[0]=3;hp.tick[1]=8;
    assert(hp.observe(0,2,true)==0);assert(hp.observe(1,4,true)==1);
    assert(hp.observe(0,4,true)==1);assert(hp.observe(1,2,true)==0);
    assert(hp.activeTarget()==115);
    XM87100Idle::Fighter idle;
    for(unsigned i=0;i<119;++i)assert(!idle.tick(true,0,70,256,472,false,144));
    assert(idle.tick(true,0,70,256,472,false,144));
    XM87100Idle::DamageMode mode;
    assert(!mode.observe(true,true));
    assert(!mode.observe(true,true));
    assert(mode.observe(true,false));
    assert(!mode.observe(true,false));
    assert(!mode.observe(false,true));
    assert(!mode.observe(true,false));
    const bool valid[4]={true,true,true,true};
    const unsigned healthy[4]={70,80,50,90},dead[4]={70,80,0,90};
    assert(!XM87100Idle::NeedsRoundRestore(8,healthy,valid));
    assert(XM87100Idle::NeedsRoundRestore(8,dead,valid));
    assert(XM87100Idle::NeedsRoundRestore(10,healthy,valid));
    idle.reset();
    for(unsigned i=0;i<119;++i)assert(!idle.tick(true,0,70,256,472,false,144));
    assert(idle.tick(true,0,70,256,472,false,144));
    std::puts("TRAINING SHORTCUTS regression PASS");
}
