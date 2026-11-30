// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy
//
// X-Men vs. Street Fighter: the training session is the toolkit's (fight/session.h); this says where the game keeps
// what it needs. What the players do (each player's step of a fight, for the frame data; a hit landing; the boxes as
// the game's hit tests read them) is told from the game's own code by the engine's shared code (fight/marvel.h), at
// the character's step (00C0D8, once a step for each of the four, the point characters first of their sides). A
// side's two characters take turns in the first two records (a tag or a knockout swaps the records: xmvsf.h), so the
// session follows the character on point; the one resting is looked after here (its health refilled with the point
// character's).
#include "alternative.h"
#include "fight.h"
#include "marvel.h"
#include "session.h"
#include "xmvsf.h"
#include "training_shortcuts.h"
#include "dizzy_state.h"
#include "../../../runtime/state.h"
#include "select_accept.h" // FBNeo Stage17, ROM P1 accept counter FF5183

namespace cps2recomp {

namespace {
    using namespace xmvsf;
    xmvsf_training::Position position;
    XM87105HP::State presets;
    XM87100Idle::State idle;
    XM87100Idle::DamageMode damageMode;
    XM87105KO::Detector ko;
    bool koResetPending=false;
    unsigned hpChoice[2]={~0u,~0u};
    unsigned target(unsigned n){return n==0?144u:presets.activeTarget();}
    bool CustomLive(Machine& m){return session::InSession()&&xmvsf_training::Live(m.ram.data());}
    void RestoreHP(unsigned base,unsigned hp){SetRam16(base+kHealth,hp);SetRam16(base+kRedHealth,hp);}

    // The game's own aids: the gauge kept full, and the partner's health refilled with the point character's
    void Hud(Machine &, std::vector<HudLine> &, std::vector<HudBox> &) {
        for (int n = 0; n < 2; n++) {
            const uint32_t player = Player(n);
            if (FeatureOn("gauge_refill")) {
                SetRam8(player + kGaugeLevel, kGaugeFull);
                SetRam16(player + kGaugeBar, kGaugeBarFull);
            }
            // The original per-character HP controller below owns regeneration.
        }
    }
} // namespace

// Host physical input is captured before session::BeforeFrame; use the
// original P1->P2 training owner only during a live fight.
void CustomTrainingBefore(Machine& m,uint16_t physicalP1){
    const bool live=CustomLive(m);
    if(live&&FeatureOn("xmvsf_training_player2")){
        m.players[1]=physicalP1;m.players[0]=0;
    }
    position.Before(m.ram.data(),m.players,live,kStart,kLeft,kRight);
    if(live&&FeatureOn("xmvsf_training_no_dizzy")){
        for(unsigned n=0;n<2;++n){
            const unsigned p=Player(n),id=Ram16(p+kCharacter);
            const unsigned capacity=xmvsf_dizzy::cap(id);
            if(capacity)SetRam8(p+0xb9,static_cast<uint8_t>(capacity));
        }
    }
}
void CustomTrainingAfter(Machine& m){
    const bool training=session::InSession(), live=CustomLive(m);
    position.After(m.ram.data(),live);
    if(!training){presets={};idle={};damageMode={};ko.reset();koResetPending=false;hpChoice[0]=hpChoice[1]=~0u;return;}
    const bool lethal=FeatureOn("xmvsf_training_ko");
    const bool resumeRegeneration=damageMode.observe(training,lethal);
    if(resumeRegeneration){
        // Reset the idle/refilled latch and re-enable the normal 120-frame
        // controller even if the mode switch happened during a native KO.
        idle.reset();ko.reset();koResetPending=false;
        if(session::HasRoundStart()){
            unsigned teamHp[4]{};bool valid[4]{};
            for(unsigned n=0;n<2;++n)for(unsigned slot=0;slot<2;++slot){
                const unsigned p=Player(n)+slot*kPartners,i=n*2+slot;
                teamHp[i]=Ram16(p+kHealth);
                valid[i]=Ram8(p)!=0u&&xmvsf_dizzy::cap(Ram16(p+kCharacter))!=0;
            }
            // Do not write health into a fighter still in a native KO
            // state: the already-supported round snapshot revives safely.
            if(XM87100Idle::NeedsRoundRestore(Ram8(kFight),teamHp,valid))
                koResetPending=true;
        }
        std::fprintf(stderr,"XMVSF TRAINING REGEN_RESUME reset=%u\n",unsigned(koResetPending));
    }
    const unsigned hp[2]={Ram16(Player(0)+kHealth),Ram16(Player(1)+kHealth)};
    const unsigned actions[2]={Ram16(Player(0)+0x60),Ram16(Player(1)+0x60)};
    if(ko.observe(true,lethal,session::HasRoundStart(),Ram8(kFight),hp,actions)>=0)
        koResetPending=true;
    if(!live){presets.seeCombat(false);idle.reset();return;}
    presets.seeCombat(true);
    for(unsigned i=0;i<2;++i){
        const unsigned choice=static_cast<unsigned>(FeatureValue(i?"xmvsf_dummy_hp2":"xmvsf_dummy_hp1"));
        const unsigned tick=choice>=1u&&choice<=9u?choice:10u;
        if(hpChoice[i]!=choice){hpChoice[i]=choice;presets.tick[i]=tick;presets.pending[i]=true;}
    }
    for(unsigned slot=0;slot<2;++slot){
        const unsigned p=Player(1)+slot*kPartners,id=Ram16(p+kCharacter),health=Ram16(p+kHealth);
        const bool valid=health>=1u&&health<=144u&&xmvsf_dizzy::cap(id)!=0;
        presets.observe(slot,id,valid);
        unsigned owner=0;
        if(valid&&presets.takeSlot(slot,owner)){RestoreHP(p,presets.target(owner));if(!slot)idle.fighters[1].reset();}
    }
    if(FeatureOn("xmvsf_training_no_dizzy")){
        for(unsigned n=0;n<2;++n){
            const unsigned p=Player(n),capacity=xmvsf_dizzy::cap(Ram16(p+kCharacter));
            if(capacity)SetRam8(p+0xb9,static_cast<uint8_t>(capacity));
        }
    }
    if(lethal){idle.reset();return;}
    for(unsigned n=0;n<2;++n){
        const unsigned p=Player(n),contact=Ram32(p+0x88);
        auto& fighter=idle.fighters[n];
        const bool hit=contact!=0&&contact!=fighter.previousContact;
        fighter.previousContact=contact;
        if(fighter.tick(true,Ram16(p+0x60),Ram16(p+kHealth),Ram16(p+kX),Ram16(p+kY),hit,target(n))){
            RestoreHP(p,target(n));
            // Refill the corresponding bench character as well, without
            // changing the dummy's individual preset or reviving dead OAM.
            const unsigned reserve=p+kPartners,hp=Ram16(reserve+kHealth);
            if(hp>=1u&&hp<=144u&&xmvsf_dizzy::cap(Ram16(reserve+kCharacter)))
                RestoreHP(reserve,n==0?144u:presets.target(presets.slotOwner[1]));
        }
    }
}
void CustomTrainingFinish(Machine& m){
    if(!koResetPending)return;
    koResetPending=false;
    if(session::RestoreRoundStart(m)){
        presets.queueAll();idle.reset();damageMode.lethal=FeatureOn("xmvsf_training_ko");ko.reset();position={};
        std::fprintf(stderr,"XMVSF TRAINING KO_LANDING_RESET\n");
    }
}
void CustomTrainingState(Archive& ar){
    ar.Pod(position);ar.Pod(presets);ar.Pod(idle);ar.Pod(ko);ar.Pod(koResetPending);ar.Pod(hpChoice);ar.Pod(damageMode);
}
void RegisterTraining() {
    session::Description d;
    d.player1 = kPlayer1;
    d.playerSize = kPlayerSize;
    d.x = kX;
    d.xLong = true;
    d.health = kHealth;
    d.healthCeiling = kRedHealth;
    d.healthFull = kHealthFull;
    d.clock = kRoundClock;
    d.clockFull = 0x99; // (in BCD: a round is being fought while it is 1 to 99)
    d.cameraXAt = marvel::CameraXAt;
    d.cameraYAt = marvel::CameraYAt;
    d.ends = marvel::Ends;
    // (no start places: "Start over" takes the round's own, which are not the same on every stage)
    d.pictureFloor = marvel::kFloorLine;
    d.fighting = [] {
        const uint8_t clock = Ram8(kRoundClock);
        return Ram8(kFight) == kFighting && clock > 0 && clock <= 0x99;
    };
    d.chosen = [](int n) { return Ram8(kChoosing + static_cast<uint32_t>(n) * kChoosingSize) >= kChoosingDone; };
    d.handoffAfterSecondPick = true;
    d.secondPickCommitted = [] {
        // Verified in FBNeo Stage17 (87.68) and independently confirmed
        // by the uploaded F10 native capture: FF5183 0->1->2.
        // Do not infer accept count from phase or a second 00B1E8 hook.
        static_assert(kChoosing + 3u == 0xFF5183u);
        return xmvsf::NativeP1TeamAccepted(Ram8(kChoosing + 3u));
    };
    d.panelHeld = marvel::PanelHeld;
    d.facingLeft = marvel::FacingLeft;
    d.moveStart = marvel::MoveStart;
    d.boxes = marvel::Boxes;
    d.wideStage = marvel::WideStage;
    d.wideSide = marvel::WideSide;
    d.wideMargin = marvel::WideMargin;
    d.wideEnds = marvel::WideEnds;
    d.stageChoices = modes::StageChoices({"The game's choice"});
    d.hud = Hud;
    d.ownFramePresentation = true;
    d.mayRefill = [](int){return false;}; // original 120-frame neutral regeneration owns HP
    d.ownAids = {"gauge_refill"};
    d.dummy.downAfter = 34;
    Game &game = TheGame();
    game.features.push_back({"gauge_refill", modes::kTraining, "Gauge refills", "Both players' hyper combo gauge kept full."});
    session::Register(d);
    game.features.push_back({"xmvsf_training_frame_data",modes::kTraining,"Original frame data","Native Stage30 external frame cards.",kFeatureTraining|kFeatureOwn});
    game.features.push_back({"xmvsf_training_no_dizzy",modes::kTraining,"No dizzy","Prevent stun accumulation in Training.",kFeatureTraining|kFeatureOwn});
    game.features.push_back({"xmvsf_training_ko",modes::kTraining,"KO enabled","Native KO and landing reset.",kFeatureTraining|kFeatureOwn});
    game.features.push_back({"xmvsf_training_player2",modes::kTraining,"Player 2 control","Route P1 controls to P2 during combat.",kFeatureTraining|kFeatureOwn});
    for(const char* name:{"xmvsf_dummy_hp1","xmvsf_dummy_hp2"})
        game.features.push_back({name,modes::kTraining,name,"P2 individual character health preset.",kFeatureTraining|kFeatureOwn,
            {"100%","10%","20%","30%","40%","50%","60%","70%","80%","90%"}});

    AddHook(HookAt(0x00C0D8), "PlayerStep", marvel::PlayerStep);
}

} // namespace cps2recomp
