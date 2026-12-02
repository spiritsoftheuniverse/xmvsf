// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy
//
// X-Men vs. Street Fighter: cheats (optional features: the launcher's Features page and the in-game menu switch
// them). Made-up play needs them to go up the ladder to its end ('make explore', game.cfg's explore features).
#include "session.h"
#include "xmvsf.h"
#include "frame_data_original.h"
#include <algorithm>

namespace cps2recomp {

namespace {
    using namespace xmvsf;

    // Presentation only: keep native infinite-time protection untouched.
    // ClockFrame is the same guest tick used by the original countdown;
    // normal FFFCF9=1 reloads 110 ticks (verified in two F9 captures).
    constexpr unsigned kNormalClockTicks=110;
    unsigned visualSeconds=99,visualTicks=0,trainingPoints=0;
    bool visualClockActive=false;

    // Version 4 earns gauge on actual contact, not on move initiation.
    // A team's two character records contain a mirrored native gauge.
    // Capture the native values before the CPU, keep real hit/block
    // awards, and reject only a net increase with no contact evidence.
    // Never reconstruct gauge spending, level rollover, or training refill.
    struct Gauge {unsigned level=0,bar=0;};
    struct ContactSample {
        unsigned hp=0,stop=0,action=0,combo=0,control=0;
        uint32_t source=0;
    };
    struct WhiffMeterFrame {
        bool active=false,damage=false;
        Gauge gauge[2]{};
        ContactSample fighters[4]{};
    };
    WhiffMeterFrame whiffMeter;
    Gauge ReadGauge(uint32_t p){return {Ram8(p+kGaugeLevel),Ram16(p+kGaugeBar)};}
    bool ValidGauge(Gauge g){return g.level<=kGaugeFull&&g.bar<=kGaugeBarFull;}
    bool Increased(Gauge before,Gauge after){
        return after.level>before.level||(after.level==before.level&&after.bar>before.bar);
    }
    ContactSample SampleContact(uint32_t p){
        return {Ram16(p+kHealth),Ram8(p+kHitStop),Ram8(p+kAction),
                Ram8(p+0x110),Ram16(p+kControl),Ram32(p+0x88)};
    }
    bool ContactOccurred(ContactSample before,ContactSample after){
        if(after.hp<before.hp||after.combo>before.combo)return true;
        const bool reloaded=after.stop>before.stop&&after.stop>=2u;
        const bool reaction=after.action==kActionGuard||after.action==kActionCrouchGuard||
                            after.action==kActionHit||after.control!=0u;
        // Guard without chip damage still reloads the defender's
        // hitstop. The source pointer may remain unchanged on multi-hit
        // projectiles; a reaction plus reload is sufficient.
        return reaction&&(reloaded||(after.source!=0u&&after.source!=before.source));
    }
    unsigned DecodeClock(unsigned bcd){
        return (bcd>>4)<=9&&(bcd&15)<=9?(bcd>>4)*10+(bcd&15):99u;
    }

    // 0155A2 and 015B6A: sub.w d5,0x210(a6), a hit's damage (D5) off the health of the character hit (A6), either of
    // a side's two. Health at nothing or below after it is a knockout (the partner then comes in, or the round is
    // lost), so one-hit knockouts take off more than a full bar; with no knockouts (a training session) a hit takes
    // no more than leaves one point.
    bool Damage(M68K &c) {
        const int side = SideOf(c.a[6]);
        if (side < 0) {
            return false;
        }
        const uint32_t record = c.a[6] & 0xFFFFFF;
        // Native D5 is the hypothetical damage before the no-KO, health,
        // or other cheat clamps. Keep scoring even at the dummy's HP floor.
        const int potentialDamage=static_cast<int16_t>(c.d[5]&0xffffu);
        if(whiffMeter.active&&potentialDamage>0)whiffMeter.damage=true;
        if(!RunningAhead()&&session::InSession()&&Ram8(kFight)==kFighting&&potentialDamage>0)
            xmvsf_frames::data.damageTick(1-side,unsigned(potentialDamage));
        if(side==1 && session::InSession() && !RunningAhead() &&
           Ram8(kFight)==kFighting && potentialDamage>0){
            trainingPoints=std::min(99999999u,trainingPoints+100u*unsigned(potentialDamage));
        }
        if ((c.d[5] & 0xFFFF) && record == Player(side)) {
            // (what comes back: the part of the bar left red, 016934, which the hit takes before this)
            session::Hit(side, c.d[5] & 0xFFFF);
        }
        if (FeatureOn(side == 0 ? "no_damage" : "no_damage_2")) {
            SetLow16(c.d[5], 0);
        } else if (side == 1 && FeatureOn("one_hit")) {
            SetLow16(c.d[5], kHealthFull + 1);
        }
        const int16_t health = static_cast<int16_t>(Ram16(record + kHealth));
        if (session::NoKnockOut() && !(session::InSession() && FeatureOn("xmvsf_training_ko")) && static_cast<int16_t>(c.d[5] & 0xFFFF) >= health) {
            SetLow16(c.d[5], static_cast<uint32_t>(health > 1 ? health - 1 : 0));
        }
        return false;
    }
} // namespace

void XmvsfWhiffMeterBefore(bool enabled){
    whiffMeter={};
    if(!enabled)return;
    whiffMeter.active=true;
    for(unsigned side=0;side<2;++side)whiffMeter.gauge[side]=ReadGauge(xmvsf::Player(side));
    for(unsigned i=0;i<4;++i)whiffMeter.fighters[i]=SampleContact(xmvsf::Player(i));
}
void XmvsfWhiffMeterAfter(){
    if(!whiffMeter.active)return;
    whiffMeter.active=false;
    if(!Ram8(xmvsf::kPlaying)||Ram16(xmvsf::kGameStep)!=xmvsf::kGameMatch)return;
    bool contact=whiffMeter.damage;
    for(unsigned i=0;i<4;++i)
        contact=contact||ContactOccurred(whiffMeter.fighters[i],SampleContact(xmvsf::Player(i)));
    if(contact)return;
    // This is before training refill, replay capture and presentation.
    // Native meter costs remain untouched, including spent full levels.
    for(unsigned side=0;side<2;++side){
        const auto before=whiffMeter.gauge[side],after=ReadGauge(xmvsf::Player(side));
        if(!ValidGauge(before)||!ValidGauge(after)||!Increased(before,after))continue;
        for(unsigned partner=0;partner<2;++partner){
            const uint32_t p=xmvsf::Player(side)+partner*xmvsf::kPartners;
            SetRam8(p+xmvsf::kGaugeLevel,static_cast<uint8_t>(before.level));
            SetRam16(p+xmvsf::kGaugeBar,static_cast<uint16_t>(before.bar));
        }
    }
}

void XmvsfHudCountersBefore(Machine& machine){
    if(RunningAhead())return;
    if(machine.frame==0 || !session::InSession() ||
       Ram16(xmvsf::kGameStep)==xmvsf::kGameChoosing)
        trainingPoints=0;
    if(machine.frame==0 || Ram8(xmvsf::kPlaying)==0 ||
       Ram16(xmvsf::kGameStep)!=xmvsf::kGameMatch ||
       Ram8(xmvsf::kFight)<xmvsf::kFighting ||
       !(FeatureOn("infinite_time") || session::NoClock())){
        visualClockActive=false;
        visualTicks=0;
    }
}

unsigned XmvsfHudClock(unsigned nativeBcd){
    return visualClockActive?visualSeconds:DecodeClock(nativeBcd);
}
unsigned XmvsfTrainingPoints(){return trainingPoints;}

void RegisterCheats() {
    AddHook(0x0155A2, "Damage", Damage);
    AddHook(0x015B6A, "DamageOther", Damage);
    // 00FB14: the frames left of the round's second, taken one off (at nothing a second comes off the clock). With
    // the cheat the frame is given back first, so the clock stands still.
    AddHook(0x00FB14, "ClockFrame", [](M68K &) {
        if (FeatureOn("infinite_time") || session::NoClock()) {
            if(!RunningAhead() && Ram8(kPlaying)!=0 && Ram16(kGameStep)==kGameMatch &&
               Ram8(kFight)==kFighting){
                if(!visualClockActive){
                    visualClockActive=true;
                    visualSeconds=DecodeClock(Ram8(kRoundClock));
                    visualTicks=Ram8(kClockFrames);
                    if(!visualTicks)visualTicks=kNormalClockTicks;
                }
                if(--visualTicks==0){
                    visualSeconds=visualSeconds?visualSeconds-1u:99u;
                    visualTicks=kNormalClockTicks;
                }
            }
            SetRam8(kClockFrames, static_cast<uint8_t>(Ram8(kClockFrames) + 1));
        }
        return false;
    });
    Game &game = TheGame();
    game.features.push_back({"no_damage", "Cheats", "No damage", "Player 1's characters' health does not go down."});
    game.features.push_back({"no_damage_2", "Cheats", "No damage, player 2",
                             "Player 2's characters' health does not go down (the opponent's, in a one-player game)."});
    game.features.push_back({"one_hit", "Cheats", "One-hit knockouts", "Player 2's characters (the opponent's, in a one-player game) go down with the first hit."});
    game.features.push_back({"infinite_time", "Cheats", "Infinite time", "The round's clock stands still."});
}

} // namespace cps2recomp
