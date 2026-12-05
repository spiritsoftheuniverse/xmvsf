#pragma once
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Optional read-only native telemetry. No reset or boot-time patch.
static void CPS2StartupTrace() {
    const char* root = std::getenv("CPS2_CAPTURE_DIR");
    const char* trace = std::getenv("CPS2_STARTUP_TRACE");
    if (!root || !*root || !trace || std::strcmp(trace,"1") || bBurnRunAheadFrame) return;
    static unsigned count = 0;
    const unsigned f = ++count;
    if (f > 1800 || (f > 5 && f % 60)) return;
    const std::string path = std::string(root)+"/cps2_startup.log";
    FILE* out = std::fopen(path.c_str(), f==1?"w":"a");
    if (!out) return;
    unsigned pixels=0, samples=0;
    if (pBurnDraw && nBurnBpp>=2 && nBurnBpp<=4 && nBurnPitch>=nCpsScreenWidth*nBurnBpp)
        for (int y=0;y<nCpsScreenHeight;y+=8)
            for (int x=0;x<nCpsScreenWidth;x+=8) {
                const UINT8* p=pBurnDraw+y*nBurnPitch+x*nBurnBpp;
                pixels += (p[0]|p[1]|(nBurnBpp>=3?p[2]:0))!=0;
                ++samples;
            }
    std::fprintf(out,"frame=%u driver=%s pc=%08X cycles=%d draw=%d pixels=%u/%u layer=%02X qsound_disabled=%d\n",
        f,BurnDrvGetTextA(DRV_NAME),unsigned(SekGetPC(-1)),int(SekTotalCycles()),
        pBurnDraw!=NULL,pixels,samples,unsigned(nBurnLayer),int(Cps2DisableQSnd));
    std::fclose(out);
}
