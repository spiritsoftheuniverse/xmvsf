#include "../../recomp/games/xmvsf/src/frame_data_original.h"
#include "../../recomp/games/xmvsf/src/frame_data_float.h"
#include <cassert>
#include <cstdio>
int main(){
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
