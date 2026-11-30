// Port of XM87.127/129/223 Storm voice filter to guest-order RAM.
// The sound path receives complete QSound register writes, independent
// of arcade/training/versus mode, team size, stage and partner pointers.
#pragma once
#include <cstdint>
#include <cstdio>

namespace cps2recomp::xmvsf_voice {
inline unsigned Word(const uint8_t* r,unsigned p){return unsigned(r[p])*256u+r[p+1];}
inline bool Storm(const uint8_t* r,unsigned b){return Word(r,b+0x52)==4 && Word(r,b+0x40)==0x22;}
inline bool Target(const uint8_t* r,unsigned b){
    if(!Storm(r,b))return false;
    const unsigned a=Word(r,b+0x60), y=Word(r,b+0x10);
    return a==0x1404 || (a==0x1204 && y>=472) ||
        (y<472 && (a==0x1802 || a==0x1A02 || a==0x1804 || a==0x180C || a==0x180E));
}
// A real active match, including the post-boss single-fighter round.
// Do not require two partners, a specific stage, or a particular player-in mask.
// Native match step 8 is the ordinary path; a real fight-status 8 also
// covers an alternate final-round step without relying on a guessed address.
inline bool Match(const uint8_t* r){
    return r && r[0x5100]!=0 &&
        (Word(r,0x5104)==8 || r[0x5000]==8);
}
struct Filter {
    uint64_t lastFrame=0, lastAttack=0;
    unsigned actor=2;
    bool haveFrame=false, haveAttack=false;
    bool muted[16]={};
    uint16_t banks[16]={};
    bool bankKnown[16]={};
    uint16_t verifiedBank=0;
    bool verifiedBankKnown=false;
    void Reset(){*this=Filter{};}
    void Observe(const uint8_t* ram,uint64_t frame,bool enabled){
        if(haveFrame && frame<lastFrame)Reset();
        haveFrame=true; lastFrame=frame;
        if(!enabled || !Match(ram)){
            haveAttack=false;actor=2;
            for(auto &m:muted)m=false;
            return;
        }
        for(unsigned side=0;side<2;++side){
            if(Target(ram,0x4000+side*0x400)){
                haveAttack=true;lastAttack=frame;actor=side;return;
            }
        }
        if(!haveAttack || frame-lastAttack>12 || actor>=2 ||
            !Storm(ram,0x4000+actor*0x400)){
            haveAttack=false;actor=2;
        }
    }
    uint16_t Transform(const uint8_t* ram,uint64_t frame,bool enabled,
                       uint8_t reg,uint16_t value,bool trace=false){
        Observe(ram,frame,enabled);
        if(reg>=0x80)return value;
        const unsigned ch=reg>>3, field=reg&7;
        // QSound bank register n actually addresses voice n+1.
        if(field==0){
            const unsigned next=(ch+1)&15;
            if(bankKnown[next] && banks[next]!=value)muted[next]=false;
            banks[next]=value;bankKnown[next]=true;
        }
        if(field==1){
            const bool candidate=enabled && Match(ram) && haveAttack && value==0x6508;
            // Preserve the original proven channel 12 behavior. Learn its
            // actual bank from the live DSP stream, then allow the identical
            // sample in other voices (not just an equal offset in any bank).
            if(candidate && ch==12 && bankKnown[ch]){
                verifiedBank=banks[ch];verifiedBankKnown=true;
            }
            muted[ch]=candidate && (ch==12 ||
                (verifiedBankKnown && bankKnown[ch] && banks[ch]==verifiedBank));
            if(trace && enabled && ram && value==0x6508)std::fprintf(stderr,
                "STORM_VOICE frame=%llu stage=%u playing=%02X step=%04X fight=%02X side=%u channel=%u bank=%04X bank_known=%u verified_bank=%04X verified=%u sample=%04X candidate=%u muted=%u P1=%04X/%04X/%04X P2=%04X/%04X/%04X\n",
                static_cast<unsigned long long>(frame),unsigned(ram[0x5113]),unsigned(ram[0x5100]),Word(ram,0x5104),
                unsigned(ram[0x5000]),actor<2?actor+1:0,ch,banks[ch],unsigned(bankKnown[ch]),
                verifiedBank,unsigned(verifiedBankKnown),value,unsigned(candidate),unsigned(muted[ch]),
                Word(ram,0x4052),Word(ram,0x4040),Word(ram,0x4060),
                Word(ram,0x4452),Word(ram,0x4440),Word(ram,0x4460));
        }
        if(enabled && field==6 && muted[ch])return 0;
        return value;
    }
};
}
