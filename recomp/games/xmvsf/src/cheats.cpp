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
