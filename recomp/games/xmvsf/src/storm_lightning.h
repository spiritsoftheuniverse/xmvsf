// Version 4: Storm Lightning Attack may hard-knock down once per combo.
// Native 961004 replay 8631..9130: confirmed contacts at 8670, 8732,
// 8795, 8860 (Storm bank 22, action 2E0E, direct source FF4000).
// Repeat airborne hits enter 1C18/0230 with +E7 bit 0 set.
// Native soft-hit references: 1C16/0220, +E7 bit 0 clear.
// Preserve native hitstop, damage, launch velocity, and recovery controller.
#pragma once
#include "tournament.h"
#include <cstdint>
#include <type_traits>

namespace cps2recomp::xmvsf_lightning {
using xmvsf_tournament::byteAt;
using xmvsf_tournament::wordAt;
using xmvsf_tournament::rawFixed;
using xmvsf_tournament::setByte;
using xmvsf_tournament::setWord;

struct Chain {
    unsigned combo=0, victimId=0xffffu, victimPick=2u;
    bool seen=false, used=false;
    void Frame(uint8_t* r,unsigned attacker,unsigned victim){
        const unsigned count=byteAt(r,attacker+0x110u);
        const unsigned id=wordAt(r,victim+0x52u);
        const unsigned pick=byteAt(r,victim+0x220u)&1u;
        if(!seen||count==0u||count<combo||id!=victimId||pick!=victimPick){
            used=false;
        }
        const bool edge=seen&&count>combo&&count!=0u;
        combo=count;victimId=id;victimPick=pick;seen=true;
        if(!edge)return;
        const unsigned action=wordAt(r,attacker+0x60u);
        // 2E0C is the exit substage of the same native super; the
        // late grounded contact at 8936 still belongs to this move.
        const bool lightning=wordAt(r,attacker+0x52u)==4u&&
            wordAt(r,attacker+0x40u)==0x22u&&
            (action==0x2e0eu||action==0x2e0cu);
        const bool contact=wordAt(r,victim+6u)==0x0cu&&
            wordAt(r,victim+8u)==0u&&byteAt(r,victim+0x85u)!=0u&&
            (rawFixed(r,victim+0x88u)&0xffffffu)==(0xff0000u|attacker);
        if(!lightning||!contact)return;
        const bool repeat=used;
        used=true;
        if(!repeat)return;
        const unsigned floor=wordAt(r,victim+0x254u);
        const unsigned y=wordAt(r,victim+0x10u);
        if(!floor||floor>=2048u||y>=floor)return;
        if(wordAt(r,victim+0x60u)!=0x1c18u||
           wordAt(r,victim+0xe0u)!=0x0230u||
           !(byteAt(r,victim+0xe7u)&1u))return;
        // Convert at the native hit onset, BEFORE substate 2 initializes
        // the reaction. Do not synthesize a neutral or air-tech input.
        setWord(r,victim+0x60u,0x1c16u);
        setWord(r,victim+0xe0u,0x0220u);
        setByte(r,victim+0xe7u,byteAt(r,victim+0xe7u)&~1u);
    }
};
struct Rules {
    Chain chain[2]{};
    void Frame(uint8_t* r,bool enabled){
        if(!r||!enabled){*this=Rules{};return;}
        for(unsigned side=0;side<2;++side)
            chain[side].Frame(r,0x4000u+side*0x400u,0x4400u-side*0x400u);
    }
};
static_assert(std::is_trivially_copyable_v<Rules>);
}
