// Extractor-only practice aids. ROM code and native collision handling unchanged.
#pragma once
#include <cstdlib>
#include <cstring>
namespace cps2_extract {
static bool practiceEnabled(const char* name){
    const char* value=std::getenv(name);
    return value&&std::strcmp(value,"1")==0;
}
static void practiceBeforeFrame(){
    const char* root=std::getenv("CPS2_CAPTURE_DIR");
    if(!root||!*root||Cps!=2||bBurnRunAheadFrame)return;
    const bool health=practiceEnabled("CPS2_INFINITE_HEALTH");
    const bool clock=practiceEnabled("CPS2_INFINITE_TIME");
    if(!health&&!clock)return;
    const char* driver=BurnDrvGetTextA(DRV_NAME);
    if(!driver)return;
    // Addresses verified in recomp/games/{mshvsf,xmvsf}/src game headers.
    const bool msh=std::strcmp(driver,"mshvsf")==0;
    if(!msh&&std::strcmp(driver,"xmvsf")!=0)return;
    const UINT32 fight=msh?0xff4800u:0xff5000u;
    const UINT32 playing=msh?0xff4900u:0xff5100u;
    if(SekReadByte(fight)!=8||!SekReadByte(playing)||
       SekReadWord(playing+4)!=8)return;
    if(health){
        const UINT32 base=msh?0xff3800u:0xff4000u;
        const UINT32 offset=msh?0x250u:0x210u;
        for(unsigned i=0;i<4;++i){
            const UINT32 p=base+i*0x400u+offset;
            // Never resurrect a defeated slot. Native damage is real;
            // the next real frame refills before new collision processing.
            const UINT32 hp=SekReadWord(p);
            if(hp>0&&hp<0x90u){
                SekWriteWord(p,0x90);
                SekWriteWord(p+0xau,0x90);
            }
        }
    }
    // Optional: keep the fractional second from reaching zero. Native
    // seconds, hitstop, motion, damage, meter and round states untouched.
    if(clock&&SekReadByte(fight+8)!=0)SekWriteByte(fight+9,60);
}
}
