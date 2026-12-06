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
        for(unsigned dir:{0u,1u,2u,4u,5u,6u,8u,9u,10u}){
            std::array<uint8_t,65536> r{};const unsigned p=0x4000+side*0x400;
            sw(r.data(),p,0x0101);r[p+3]=1;sw(r.data(),p+0x52,kBison);
            sw(r.data(),p+8,2);sw(r.data(),p+0x10,300);sw(r.data(),p+0x60,mode==6?0x0200:0x020c);
            r[p+0xa0]=uint8_t(mode);r[p+0x4b]=facing?1:0;sl(r.data(),p+0x68,box);
            sw(r.data(),p+0xcc,0x0304);sw(r.data(),p+0xce,0x0200);
            const auto initial=r;
            Controller c;
            const unsigned in=dir|0x70,d=dashDirection(dir,facing);
            uint16_t p1=side?0:in,p2=side?in:0;
            c.before(r.data(),rom.data(),rom.size(),p1,p2,false);assert(r==initial);
            assert((side?p2:p1)==in);
            // The first staggered HP pulse cannot dispatch a normal.
            p1=side?0:dir|0x40;p2=side?dir|0x40:0;
            c.before(r.data(),rom.data(),rom.size(),p1,p2,true);
            assert((side?p2:p1)==dir&&r==initial);
            c.restore(p1,p2);
            assert((side?p2:p1)==(dir|0x40));
            p1=side?0:in;p2=side?in:0;
            c.before(r.data(),rom.data(),rom.size(),p1,p2,true);
            assert((side?p2:p1)==dir);
            assert(w(r.data(),p+0xa0)==(0x3c00|mode));
            assert(w(r.data(),p+0x60)==pose(d,facing).action);
            assert(l(r.data(),p+0x34)==pose(d,facing).observedFrameRecord);
            assert(w(r.data(),p+0x4e)==24&&r[p+0x131]==1);
            assert(w(r.data(),p+0xcc)==4&&w(r.data(),p+0xce)==0);
            assert(l(r.data(),p+0x14)==uint32_t(motion(d).vx));
            assert(l(r.data(),p+0x1c)==uint32_t(motion(d).vy));
            c.restore(p1,p2);assert((side?p2:p1)==in);
            c.before(r.data(),rom.data(),rom.size(),p1,p2,true);
            assert((side?p2:p1)==dir); // held chord cannot attack
            c.restore(p1,p2);
            p1=side?0:dir;p2=side?dir:0;
            c.before(r.data(),rom.data(),rom.size(),p1,p2,true);c.restore(p1,p2);
            p1=side?0:dir|0x40;p2=side?dir|0x40:0;
            c.before(r.data(),rom.data(),rom.size(),p1,p2,true);
            assert((side?p2:p1)==(dir|0x40)); // new punch can cancel
            if(d&kDown){
                sl(r.data(),p+0x10,0x01d90000);
                const auto vy=l(r.data(),p+0x1c);
                c.after(r.data());assert(l(r.data(),p+0x10)==kHoverY&&l(r.data(),p+0x1c)==vy);
                sw(r.data(),p+0xa0,0x283c);sl(r.data(),p+0x10,0x01d90000);
                c.after(r.data());assert(l(r.data(),p+0x10)==0x01d90000&&l(r.data(),p+0x1c)==vy);
                sw(r.data(),p+0xa0,0x3c00|mode);sw(r.data(),p+0x10,300);sw(r.data(),p+0x12,0);
            }
            c.restore(p1,p2);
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
