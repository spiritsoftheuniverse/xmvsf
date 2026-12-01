#include "../../recomp/games/xmvsf/src/frame_data_original.h"
#include "../../recomp/games/xmvsf/src/frame_data_float.h"
#include <cassert>
#include <cstdio>
static void multiWindow(unsigned family){
    static XM30FrameData f;
    f.clear(false);f.setEnabled(true);f.beginCombat();
    XM41ActorSample a{},b{};a.valid=b.valid=true;
    a.sourceBase=0xff4000;b.sourceBase=0xff4400;
    a.health=b.health=144;
    a.animPtr=0x1000;b.animPtr=0x2000;
    XM30Sample attack{},idle{};
    f.onFrame(idle,idle,a,b);
    f.press(0,0x80);
    a.action=family;a.mode=family<<8;a.nativeAction=family<<8;a.nativeStep=2;a.attackPhase=0x80;
    for(int i=0;i<10;++i){
        a.animTimer=10-i;
        attack.melee.active=(i==1||i==2||i==5||i==6||i==7);
        attack.melee.sourceBase=a.sourceBase;
        f.onFrame(attack,idle,a,b);
    }
    assert(f.count==1);
    const auto& e=f.history[0];
    assert(e.attackFamily==family);
    assert(e.active==5);
    assert(xm30ActiveAt(e,e.firstFrame));
    assert(xm30ActiveAt(e,e.firstFrame+1));
    assert(!xm30ActiveAt(e,e.firstFrame+2));
    assert(xm30ActiveAt(e,e.firstFrame+4));
    assert(xm30ActiveAt(e,e.firstFrame+6));
    assert(!xm30ActiveAt(e,e.firstFrame+7));
}
static void damageCounter(){
    static XM30FrameData f;
    f.setEnabled(true);f.beginCombat();
    XM41ActorSample a{},b{};a.valid=b.valid=true;
    a.sourceBase=0xff4000;b.sourceBase=0xff4400;
    a.health=144;b.health=1;
    XM30Sample attack{},idle{};
    f.onFrame(idle,idle,a,b);
    f.press(0,0x80);
    a.action=0x28;a.mode=0x2800;a.nativeAction=0x1400;a.attackPhase=0x80;
    attack.melee.active=true;attack.melee.sourceBase=a.sourceBase;
    f.onFrame(attack,idle,a,b);
    assert(f.count==1);
    f.damageTick(0,7);f.damageTick(0,5);
    f.onFrame(attack,idle,a,b);
    assert(f.history[0].damage==12);
    f.onFrame(attack,idle,a,b);
    assert(f.history[0].damage==12);
    f.damageTick(0,9);
    f.onFrame(attack,idle,a,b);
    assert(f.history[0].damage==21);
    f.clear();assert(f.damageTicks[0]==0&&f.count==0);
}
int main(){
    damageCounter();
    multiWindow(0x2c);
    XM30Event ticks{};ticks.inputFrame=10;
    xm30MarkActive(ticks,12);xm30MarkActive(ticks,13);xm30MarkActive(ticks,13);
    xm30MarkActive(ticks,16);
    assert(ticks.active==3&&xm30ActiveAt(ticks,12)&&!xm30ActiveAt(ticks,14)&&xm30ActiveAt(ticks,16));

    static XM30FrameData f;
    f.setEnabled(true);f.beginCombat();
    f.direction(0,false,true,false,false);
    f.direction(0,false,true,false,true);
    f.direction(0,false,false,false,true);
    f.press(0,0x80);f.press(0,0x81);
    assert(f.track[0].pending==0&&f.track[0].pendingButtons==3u);
    assert(f.track[0].pendingDirectionCount>=1);
    assert(f.track[1].pending==-1);
    XM30TimelineWrap wrap{};wrap.start=10;wrap.finish=210;wrap.ticksPerRow=100;
    assert(wrap.rows()==3&&wrap.row(110)==1&&wrap.column(110)==0);
    XM30Event e{};e.attackFamily=0x2e;e.attackObserved=true;
    e.inputWallFrame=10;e.lastWallFrame=15;e.attackStartFrame=4;
    XM30WallTick t{};t.wall=12;t.native=5;t.opponentHitStop=true;
    assert(xm30VisualHeld(t,e,12,5));
    e.attackFamily=0x2c;assert(!xm30VisualHeld(t,e,12,5));
    t.stopped=true;assert(xm30VisualHeld(t,e,12,5));
    assert(xm30FloatPose(119,8).rise==39);
    assert(xm30FloatPose(125,8).alpha==0);
    f.setEnabled(false);assert(!f.enabled&&f.count==0&&f.track[0].pending==-1);
    std::puts("XMVSF ORIGINAL FRAME DATA PASS");
}
