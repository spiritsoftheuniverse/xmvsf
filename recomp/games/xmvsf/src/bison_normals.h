#pragma once
#include <cstdint>
#include <cstdio>
#include <cstdlib>

namespace cps2recomp::xmvsf_bison_normals {
inline unsigned w(const uint8_t* r,unsigned p){return unsigned(r[p])*256+r[p+1];}
inline uint32_t l(const uint8_t* r,unsigned p){return (uint32_t(w(r,p))<<16)|w(r,p+2);}
inline void sw(uint8_t* r,unsigned p,unsigned v){r[p]=uint8_t(v>>8);r[p+1]=uint8_t(v);}
inline void sl(uint8_t* r,unsigned p,uint32_t v){sw(r,p,v>>16);sw(r,p+2,v);}
constexpr unsigned Bison=0x1c;
constexpr unsigned actor(unsigned side){return 0x4000+side*0x400;}

// Capture 20261205-181808: Bison 1204 @ E55DC (hit 48) then
// E55EC (hit 18). The latter's ordinary victim reaction is
// 1C04 / 0030, unlike Magneto's 1C04 / 0230 first kick.
// Select the native pop-up initializer before hitstop expires.
// Don't copy donor HP, stun, attacker identity, hitbox, animation,
// position, or dizzy reaction.
inline bool secondHK(const uint8_t* r,unsigned p){
    return w(r,p+0x52)==Bison&&w(r,p+6)==0&&
        w(r,p+0x60)==0x1204&&r[p+0xa0]==0x28&&
        w(r,p+0x70)==0x18&&l(r,p+0x34)==0x0e55ec&&
        (r[p+0x64]&0x80)&&w(r,p+0x10)>=w(r,p+0x254);
}
inline bool verticalReaction(uint8_t* r,unsigned p,unsigned v,unsigned oldHp){
    if(!secondHK(r,p)||w(r,v+0x210)>=oldHp||w(r,v+0x210)==0||
       w(r,v+6)!=0x0c||w(r,v+8)!=0||r[v+0x85]==0||
       (l(r,v+0x88)&0xffffff)!=(0xff0000|p)||
       w(r,v+0x60)!=0x1c04||w(r,v+0xe0)!=0x0030||
       w(r,v+0x10)!=w(r,v+0x254))return false;
    // Match the donor's pending hit-reaction fields (1199/1307/1392).
    // The native victim step selects its own 1C20 animation and
    // computes the initial upward trajectory after hitstop.
    sw(r,v+0xe0,0x0230);
    sw(r,v+0xa4,0x0400);
    sw(r,v+0xac,0x1e00);
    sw(r,v+0xec,0xfff8);
    sw(r,v+0x126,0x000b);
    sw(r,v+0x128,0);
    sl(r,v+0x12a,0xfffed000);
    sl(r,v+0x14,0);sl(r,v+0x18,0);sl(r,v+0x1c,0);sl(r,v+0x20,0x6000);
    return true;
}
// Candidate character-specific magic-series selector. Observed 04
// for Bison and 05 for Magneto across all captured movement states.
// Restrict the experimental substitution to superjump locomotion,
// superjump normal attacks and a dash with superjump origin.
inline bool sjSelector(const uint8_t* r,unsigned p){
    if(w(r,p+0x52)!=Bison||w(r,p+6)||!w(r,p)||
       r[p+0xab]!=4||!r[p+0xaa])return false;
    const unsigned mode=w(r,p+0xa0),action=w(r,p+0x60);
    if(r[p+0xa0]==0x1a||r[p+0xa0]==0x1c)return true;
    if(mode==0x3c1c)return true;
    if(r[p+0xa0]==0x28&&(mode&255)==0x1c&&
       ((action&0xff00)==0x1800||(action&0xff00)==0x1a00))return true;
    return false;
}
struct Frame {
    unsigned ids[2]{},hp[2]{};
    bool borrowed[2]{},live=false;
    void before(uint8_t* r,bool enabled){
        *this=Frame{};
        if(!enabled||!r)return;
        live=true;
        for(unsigned s=0;s<2;++s){
            const unsigned p=actor(s);
            ids[s]=w(r,p+0x52);hp[s]=w(r,p+0x210);
            if(sjSelector(r,p)){r[p+0xab]=5;borrowed[s]=true;}
        }
    }
    void after(uint8_t* r){
        if(!live||!r)return;
        for(unsigned s=0;s<2;++s){
            const unsigned p=actor(s);
            if(borrowed[s]&&w(r,p+0x52)==Bison&&r[p+0xab]==5)r[p+0xab]=4;
        }
        for(unsigned s=0;s<2;++s){
            const unsigned p=actor(s),v=actor(s^1);
            if(ids[s]!=Bison||w(r,v+0x52)!=ids[s^1])continue;
            if(verticalReaction(r,p,v,hp[s^1])&&std::getenv("XMVSF_BISON_DASH_TRACE"))
                std::fprintf(stderr,"XMVSF BISON STANDING HK SECOND POP side=%u profile=0230\n",s+1);
        }
        live=false;
    }
};
} // namespace cps2recomp::xmvsf_bison_normals
