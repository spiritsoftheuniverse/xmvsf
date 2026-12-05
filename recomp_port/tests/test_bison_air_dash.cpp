#include "../../recomp/games/xmvsf/src/bison_air_dash.h"
#include <cassert>
#include <cstdio>
using namespace cps2recomp::xmvsf_bison_air_dash;
int main() {
    constexpr unsigned right[16] = {0,0x3610,0x3608,0,0x360c,0x360e,0x360a,0,
                                    0x3604,0x3612,0x3606,0,0,0,0,0};
    for (unsigned dir=0; dir<16; ++dir) {
        const unsigned mirror=(dir&12)|((dir&1)<<1)|((dir&2)>>1);
        assert(pose(dir,true).action==right[dir]);
        assert(pose(dir,false).action==right[mirror]);
        assert(pose(dir|0x180,true).action==right[dir]);
        assert((pose(dir,true).observedFrameRecord!=0)==(right[dir]!=0));
    }
    assert(pose(kUp|kRight,true).observedFrameRecord==0x0e72c4);
    assert(pose(kUp|kLeft,false).observedFrameRecord==0x0e72c4);
    std::puts("Bison native flight pose mapping PASS (32 directional/facing combinations)");
}
