#include "../../recomp/games/xmvsf/src/bison_air_dash.h"
#include <array>
#include <cassert>
#include <cstdio>
#include <vector>
using namespace cps2recomp::xmvsf_bison_air_dash;
int main(){
    constexpr unsigned actions[16]={0,0x3610,0x3608,0,0x360c,0x360e,0x360a,0,0x3604,0x3612,0x3606,0,0,0,0,0};
    for(unsigned d=0;d<16;++d){
        const auto mirror=(d&12)|((d&1)<<1)|((d&2)>>1);
        assert(pose(d,true).action==actions[d]);
        assert(pose(d,false).action==actions[mirror]);
        assert(pose(d|0x70,true).action==actions[d]);
    }
    assert(motion(1).vx==0xc8000&&motion(1).ax==-0x3000);
    assert(motion(10).vx==-0x98000&&motion(10).vy==-0x90000);
    assert(motion(4).vy==0xc0000&&motion(4).ay==-0x2c00);
    std::vector<uint8_t> rom(0x100000);
    constexpr unsigned table=0xe7000,section=0xe7100,box=0x9e9a4;
    sl(rom.data(),0x08a918+kBison*2,table);sw(rom.data(),table+0x36,section-table);
    for(unsigned d=0;d<16;++d){
        const Pose a=pose(d,true);if(!a.action)continue;
        sw(rom.data(),section+(a.action&255),a.observedFrameRecord-section);
        sw(rom.data(),a.observedFrameRecord+2,5);
    }
    for(unsigned mode:{6u,0x1cu})for(unsigned side:{0u,1u})for(bool facing:{false,true}){
        for(unsigned dir:{1u,2u,4u,5u,6u,8u,9u,10u}){
            std::array<uint8_t,65536> r{};const unsigned p=0x4000+side*0x400;
            sw(r.data(),p,0x0101);r[p+3]=1;sw(r.data(),p+0x52,kBison);
            sw(r.data(),p+8,2);sw(r.data(),p+0x10,300);sw(r.data(),p+0x60,mode==6?0x0200:0x020c);
            r[p+0xa0]=uint8_t(mode);r[p+0x4b]=facing?1:0;sl(r.data(),p+0x68,box);
            const auto initial=r;
            Controller c;
            const unsigned in=dir|0x70;
            c.before(r.data(),rom.data(),rom.size(),side?0:in,side?in:0,false);assert(r==initial);
            c.before(r.data(),rom.data(),rom.size(),side?0:in,side?in:0,true);
            assert(w(r.data(),p+0xa0)==(0x3c00|mode));
            assert(w(r.data(),p+0x60)==pose(dir,facing).action);
            assert(l(r.data(),p+0x34)==pose(dir,facing).observedFrameRecord);
            assert(w(r.data(),p+0x4e)==24&&r[p+0x131]==1);
            assert(l(r.data(),p+0x14)==uint32_t(motion(dir).vx));
            assert(l(r.data(),p+0x1c)==uint32_t(motion(dir).vy));
            assert(w(r.data(),p+0x10)==300&&w(r.data(),p+0x52)==kBison);
            assert(!begin(r.data(),p,rom.data(),rom.size(),in));
            auto bad=initial;
            assert(!begin(bad.data(),p,rom.data(),1,in)&&bad==initial);
            bad[p+0xa0]=0x38;const auto flight=bad;
            assert(!begin(bad.data(),p,rom.data(),rom.size(),in)&&bad==flight);
        }
    }
    std::puts("Bison native dash entry regression PASS");
}
