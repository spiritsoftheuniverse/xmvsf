// V4 native dash startup only, adapted from FBNeo 87.220.
// No input synthesis, velocity/position writes, neutral rewind, or FS recovery.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <type_traits>
namespace cps2recomp::xmvsf_dash {
inline unsigned b(const uint8_t* r,unsigned p){return r[p&0xffffu];}
inline unsigned w(const uint8_t* r,unsigned p){return (b(r,p)<<8)|b(r,p+1);}
inline uint32_t d(const uint8_t* r,unsigned p){return (uint32_t(w(r,p))<<16)|w(r,p+2);}
inline void sw(uint8_t* r,unsigned p,unsigned v){r[p&0xffffu]=uint8_t(v>>8);r[(p+1)&0xffffu]=uint8_t(v);}
inline bool ground(unsigned mode){return mode==0x14u||mode==0x16u;}
inline bool air(unsigned mode){return mode==0x3cu;}
inline bool dash(unsigned mode){return ground(mode)||air(mode);}
inline bool timerMayAdvance(unsigned timer){return timer>1u&&timer<0x1000u;}
struct Actor {
    bool valid=false,tracking=false,eligible=false;
    unsigned id=0,mode=0;
    uint32_t x=0;
};
struct Controller {
    Actor actors[2]{};
    unsigned lastFrame=~0u;
    bool active=false;
    void reset(){*this=Controller{};}
    void frame(unsigned f,uint8_t* r,bool enabled){
        if(!r||!enabled||b(r,0x5000)!=8u){if(active)reset();return;}
        if(active&&f<lastFrame)reset();
        if(active&&f==lastFrame)return;
        active=true;lastFrame=f;
        for(unsigned side=0;side<2;++side){
            const unsigned p=0x4000u+side*0x400u,other=0x4400u-side*0x400u;
            auto& a=actors[side];
            const unsigned id=w(r,p+0x52),mode=b(r,p+0xa0),control=w(r,p+6);
            const uint32_t x=d(r,p+0xc),vx=d(r,p+0x14);
            if(!w(r,p)||id>0x24u||(id&1u)){a=Actor{};continue;}
            if(a.valid&&a.id!=id)a=Actor{};
            // Never accelerate offscreen forced entries, tag/FS returns or
            // a hit-controlled actor. The original ROM owns those paths.
            const int64_t gap=int64_t(int32_t(x))-int64_t(int32_t(d(r,other+0xc)));
            const bool inView=w(r,other)!=0u&&gap>-0x01c00000LL&&gap<0x01c00000LL;
            const bool own=control==0u&&inView;
            const bool entry=!a.valid||a.id!=id||a.mode!=mode;
            if(!own||!dash(mode)){
                a.tracking=false;
                // A real preceding player-controlled state, not an offscreen
                // or already-running dash, authorizes the next native dash.
                a.eligible=own&&!dash(mode);
            }else{
                if(entry){a.tracking=a.eligible;a.eligible=false;}
                else if(x!=a.x)a.tracking=false;
                // Forward (14) and reverse (16) ground modes use the same
                // native positive countdown rule, irrespective of facing.
                // Air dash retains the original entry-only shortening.
                const unsigned timer=w(r,p+0x3e);
                // Reverse dash may preload negative velocity on its entry
                // frame. Remove that first hold only if X has not moved;
                // subsequent moving animation retains native timing.
                const bool stationary=x==a.x;
                const bool waiting=a.tracking&&
                    ((ground(mode)&&stationary&&(vx==0u||entry))||(air(mode)&&entry));
                if(entry&&std::getenv("XMVSF_DASH_TRACE"))
                    std::fprintf(stderr,"XMVSF DASH ENTRY frame=%u side=%u id=%02X mode=%02X action=%04X eligible=%u stationary=%u timer=%u facing=%u vx=%08X\n",
                        f,side+1,id,mode,w(r,p+0x60),unsigned(a.tracking),unsigned(stationary),timer,b(r,p+0x4b)&1u,vx);
                if(waiting&&timerMayAdvance(timer)){
                    sw(r,p+0x3e,1u);
                    if(std::getenv("XMVSF_DASH_TRACE"))
                        std::fprintf(stderr,"XMVSF DASH NO_STARTUP_WAIT frame=%u side=%u id=%02X mode=%02X action=%04X timer=%u->1 facing=%u x=%08X vx=%08X\n",
                            f,side+1,id,mode,w(r,p+0x60),timer,b(r,p+0x4b)&1u,x,vx);
                }
                if(air(mode)||vx!=0u)a.tracking=false;
            }
            a.valid=true;a.id=id;a.mode=mode;a.x=x;
        }
    }
};
static_assert(std::is_trivially_copyable_v<Controller>);
}
