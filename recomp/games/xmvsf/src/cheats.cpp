// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy
//
// X-Men vs. Street Fighter: cheats (optional features: the launcher's Features page and the in-game menu switch
// them). Made-up play needs them to go up the ladder to its end ('make explore', game.cfg's explore features).
#include "session.h"
#include "xmvsf.h"
#include "mshvsf_fx_events.h"
#include "frame_data_original.h"
#include "../../../runtime/state.h"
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
    // Defer the native startup award instead of destroying it. Pay it
    // once when that attack actually contacts, not on every subsequent
    // hit. A missed move's award expires with its action/projectiles.
    struct Gauge {unsigned level=0,bar=0;};
    struct ContactSample {
        unsigned hp=0,stop=0,action=0,combo=0,control=0;
        uint32_t source=0;
    };
    struct WhiffMeterFrame {
        bool active=false,damage[2]{};
        Gauge gauge[2]{};
        ContactSample fighters[4]{};
        uint32_t projectiles[2][12]{};
    };
    WhiffMeterFrame whiffMeter;
    struct AttackCredit {
        unsigned units=0,family=0,action=0,mode=0,identity=0;
        bool current=false;
        uint32_t objects[12]{};
    };
    // A pending projectile may outlive its owner's next move. Separate
    // tickets keep unrelated contact from cashing a previous whiff.
    AttackCredit attackCredit[2][12]{};
    void SampleProjectiles(unsigned side,uint32_t (&out)[12]){
        for(unsigned i=0;i<12;++i){
            const uint32_t obj=Ram32(kThrownList+side*kThrownListSpace-(i+1)*4u)&0xffffffu;
            if(obj<0xff5000u||obj>0xffff00u)break;
            out[i]=obj;
        }
    }
    bool Contains(const uint32_t (&list)[12],uint32_t obj){
        if(!obj)return false;
        for(auto item:list)if(item==obj)return true;
        return false;
    }
    void AddObject(AttackCredit& credit,uint32_t obj){
        if(!obj||Contains(credit.objects,obj))return;
        for(auto& item:credit.objects)if(!item){item=obj;return;}
    }
    XM41ActorSample MeterActor(unsigned side){
        const uint32_t p=Player(side);
        XM41ActorSample actor{};
        actor.valid=Ram8(p)!=0;
        actor.nativeAction=Ram16(p+0x60);
        actor.mode=Ram16(p+0xa0);
        actor.attackPhase=Ram8(p+0x64);
        return actor;
    }
    unsigned MeterIdentity(unsigned side){
        const uint32_t p=Player(side);
        return Ram16(p+kCharacter)*2u+(Ram8(p+0x220)&1u);
    }
    unsigned GaugeUnits(Gauge g){return g.level*kGaugeBarFull+g.bar;}
    Gauge AddGauge(Gauge g,unsigned units){
        if(!units||g.level>=kGaugeFull)return g;
        const unsigned total=std::min(unsigned(kGaugeFull)*kGaugeBarFull,GaugeUnits(g)+units);
        return {total/kGaugeBarFull,total%kGaugeBarFull};
    }
    void WriteGauge(unsigned side,Gauge g){
        for(unsigned partner=0;partner<2;++partner){
            const uint32_t p=Player(side)+partner*kPartners;
            SetRam8(p+kGaugeLevel,static_cast<uint8_t>(g.level));
            SetRam16(p+kGaugeBar,static_cast<uint16_t>(g.bar));
        }
    }
    AttackCredit* CurrentCredit(unsigned side){
        for(auto& credit:attackCredit[side])if(credit.units&&credit.current)return &credit;
        return nullptr;
    }
    void UpdateCredits(unsigned side,const XM41ActorSample& actor,
                       const uint32_t (&objects)[12]){
        for(auto& credit:attackCredit[side]){
            if(!credit.units)continue;
            if(credit.current&&(credit.identity!=MeterIdentity(side)||
               !xm30SameNativeAttack(actor,credit.family,credit.action,credit.mode)))
                credit.current=false;
            // Drop disappeared objects before the ROM can reuse the
            // address for another projectile in a later frame.
            for(auto& obj:credit.objects)
                if(obj&&!Contains(objects,obj)&&!Contains(whiffMeter.projectiles[side],obj))obj=0;
        }
    }
    void AttachNewObjects(unsigned side,const uint32_t (&objects)[12]){
        auto* current=CurrentCredit(side);
        if(!current)return;
        for(auto obj:objects)
            if(obj&&!Contains(whiffMeter.projectiles[side],obj))AddObject(*current,obj);
    }
    void ExpireCredits(unsigned side,const uint32_t (&objects)[12]){
        for(auto& credit:attackCredit[side]){
            if(!credit.units)continue;
            bool alive=false;
            for(auto& obj:credit.objects){
                if(obj&&!Contains(objects,obj))obj=0;
                alive=alive||obj!=0;
            }
            if(!credit.current&&!alive)credit={};
        }
    }
    void DeferAward(unsigned side,unsigned units,const XM41ActorSample& actor,
                    const uint32_t (&objects)[12]){
        const unsigned family=xm30NativeAttackFamily(actor);
        if(!family)return; // no move owns this award
        // Each new startup award begins a new attack tenure. A detached
        // projectile retains its own old ticket, never the new move's.
        for(auto& credit:attackCredit[side])credit.current=false;
        ExpireCredits(side,objects);
        for(auto& credit:attackCredit[side])if(!credit.units){
            credit.units=units;credit.family=family;credit.action=actor.nativeAction;
            credit.mode=actor.mode;credit.identity=MeterIdentity(side);credit.current=true;
            return;
        }
    }
    unsigned PayContact(unsigned side,uint32_t source){
        source&=0xffffffu;
        // Exact linked projectile identity takes precedence over the
        // actor's current attack, which could now be an unrelated whiff.
        for(auto& credit:attackCredit[side])
            if(credit.units&&Contains(credit.objects,source)){
                const unsigned units=credit.units;credit={};return units;
            }
        if(source&&SideOf(source)!=int(side))return 0;
        if(auto* credit=CurrentCredit(side)){
            const unsigned units=credit->units;*credit={};return units;
        }
        return 0;
    }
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
        if(after.hp<before.hp)return true;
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
        xmvsf_fx::Damage(c,record,potentialDamage); // read-only native impact evidence
        if(whiffMeter.active&&potentialDamage>0)whiffMeter.damage[side]=true;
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
    if(!enabled){
        for(auto& team:attackCredit)for(auto& credit:team)credit={};
        return;
    }
    whiffMeter.active=true;
    for(unsigned side=0;side<2;++side){
        whiffMeter.gauge[side]=ReadGauge(xmvsf::Player(side));
        SampleProjectiles(side,whiffMeter.projectiles[side]);
    }
    for(unsigned i=0;i<4;++i)whiffMeter.fighters[i]=SampleContact(xmvsf::Player(i));
}
void XmvsfWhiffMeterAfter(){
    if(!whiffMeter.active)return;
    whiffMeter.active=false;
    if(!Ram8(xmvsf::kPlaying)||Ram16(xmvsf::kGameStep)!=xmvsf::kGameMatch)return;
    bool contact[2]={whiffMeter.damage[0],whiffMeter.damage[1]};
    unsigned refund[2]{};
    ContactSample now[4]{};
    for(unsigned i=0;i<4;++i){
        now[i]=SampleContact(xmvsf::Player(i));
        contact[i&1u]=contact[i&1u]||ContactOccurred(whiffMeter.fighters[i],now[i]);
        // Combo counter belongs to the attacker, not the defender.
        if(now[i].combo>whiffMeter.fighters[i].combo)contact[1u-(i&1u)]=true;
    }
    uint32_t objects[2][12]{};
    for(unsigned side=0;side<2;++side){
        SampleProjectiles(side,objects[side]);
        // Do not assign a newly spawned projectile to the previous
        // move when a new startup award is being issued in this frame.
        const auto actor=MeterActor(side);
        const auto before=whiffMeter.gauge[side],after=ReadGauge(Player(side));
        const bool freshAward=!contact[0]&&!contact[1]&&ValidGauge(before)&&
            ValidGauge(after)&&Increased(before,after);
        auto* current=CurrentCredit(side);
        if(!freshAward&&current&&current->identity==MeterIdentity(side)&&
            xm30SameNativeAttack(actor,current->family,current->action,current->mode))
            AttachNewObjects(side,objects[side]);
    }
    for(unsigned victim=0;victim<2;++victim){
        if(!contact[victim])continue;
        const unsigned side=1u-victim;
        for(unsigned i=victim;i<4;i+=2){
            if(ContactOccurred(whiffMeter.fighters[i],now[i])||
               (i==victim&&whiffMeter.damage[victim]))
                refund[side]+=PayContact(side,now[i].source);
        }
        // Native combo edge can prove a contact even at the HP floor.
        if(!refund[side]&&now[side].combo>whiffMeter.fighters[side].combo)
            refund[side]+=PayContact(side,now[victim].source);
    }
    for(unsigned side=0;side<2;++side){
        const auto actor=MeterActor(side);
        UpdateCredits(side,actor,objects[side]);
        const auto before=whiffMeter.gauge[side],after=ReadGauge(xmvsf::Player(side));
        if(!ValidGauge(before)||!ValidGauge(after)){ExpireCredits(side,objects[side]);continue;}
        Gauge final=after;
        if(!contact[0]&&!contact[1]&&Increased(before,after)){
            // Replay 1291 -> 1305: Cyclops earns +5 at beam startup,
            // then +5 on hit; blocked beams award +2 after startup +5.
            // Store the removed startup units without granting them yet.
            DeferAward(side,GaugeUnits(after)-GaugeUnits(before),actor,objects[side]);
            AttachNewObjects(side,objects[side]);
            final=before;
        }
        final=AddGauge(final,refund[side]);
        if(final.level!=after.level||final.bar!=after.bar)WriteGauge(side,final);
        ExpireCredits(side,objects[side]);
    }
}
void XmvsfWhiffMeterState(Archive& ar){
    // Credits are gameplay state, not transient rendering history.
    constexpr uint32_t mark=0x574d4334u;
    if(ar.Saving()||ar.NextMark(mark)){
        ar.Mark(mark);ar.Pod(attackCredit);
    }else{
        for(auto& team:attackCredit)for(auto& credit:team)credit={};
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
