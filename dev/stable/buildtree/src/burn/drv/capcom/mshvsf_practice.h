// Extractor-only MSHVSF practice aids. No ROM, startup, input, or collision patches.
#pragma once
#include <cstdlib>
#include <cstring>
#include <cstdio>
namespace cps2_extract {
static bool practiceEnabled(const char* name){
    const char* value=std::getenv(name);
    return value&&std::strcmp(value,"1")==0;
}
// CpsRamFF is the native word-swapped 68000 work RAM. Match the original
// capture layout and avoid handler-dependent writes to the mapped bus.
static unsigned practiceRead8(unsigned a){return CpsRamFF[(a&0xffffu)^1u];}
static unsigned practiceRead16(unsigned a){return (practiceRead8(a)<<8)|practiceRead8(a+1);}
static void practiceWrite8(unsigned a,unsigned v){CpsRamFF[(a&0xffffu)^1u]=static_cast<UINT8>(v);}
static void practiceWrite16(unsigned a,unsigned v){practiceWrite8(a,v>>8);practiceWrite8(a+1,v);}
static void practiceBeforeFrame(){
    const char* root=std::getenv("CPS2_CAPTURE_DIR");
    if(!root||!*root||Cps!=2||!CpsRamFF||bBurnRunAheadFrame)return;
    const bool health=practiceEnabled("CPS2_INFINITE_HEALTH");
    const bool gauge=practiceEnabled("CPS2_INFINITE_GAUGE");
    const bool clock=practiceEnabled("CPS2_INFINITE_TIME");
    if(!health&&!gauge&&!clock)return;
    const char* driver=BurnDrvGetTextA(DRV_NAME);
    if(!driver||std::strcmp(driver,"mshvsf")!=0)return;
    // Confirmed by the MSHVSF game definitions and actual replay RAM.
    if(practiceRead8(0x4800)!=8||!practiceRead8(0x4900)||
       practiceRead16(0x4904)!=8)return;
    static bool announced=false;
    if(!announced){
        std::fprintf(stderr,"MSHVSF PRACTICE ACTIVE health=%d gauge=%d time=%d\n",int(health),int(gauge),int(clock));
        announced=true;
    }
    for(unsigned i=0;i<4;++i){
        const unsigned p=0x3800u+i*0x400u;
        const unsigned hp=practiceRead16(p+0x250u);
        // Both active fighters and their partners. Do not resurrect a KO.
        // Damage, hitstop, impact FX and native reactions still run normally.
        if(health&&hp>0&&hp<=0x90u){
            if(hp!=0x90u)practiceWrite16(p+0x250u,0x90u);
            if(practiceRead16(p+0x25au)!=0x90u)practiceWrite16(p+0x25au,0x90u);
        }
        // In the recorded game, stock and bar are mirrored into the partner
        // record. Keep both copies full so tags never lose the cheat.
        if(gauge){
            if(practiceRead8(p+0x254u)!=3u)practiceWrite8(p+0x254u,3u);
            if(practiceRead16(p+0x252u)!=0x90u)practiceWrite16(p+0x252u,0x90u);
        }
    }
    // Keep the native clock from expiring, without touching the game phase.
    if(clock&&practiceRead8(0x4808)!=0)practiceWrite8(0x4809,60);
}
}
