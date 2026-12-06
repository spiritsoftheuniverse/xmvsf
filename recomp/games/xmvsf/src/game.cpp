// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy
//
// X-Men vs. Street Fighter: what the game's own sources add to the port (see PROGRESS.md).
#include "alternative.h"
#include "battle.h"
#include "colours.h"
#include "game.h"
#include "marvel.h"
#include "session.h"
#include "tag.h"
#include "xmvsf.h"
#include "mshvsf_fx_events.h"
#include "tournament.h"
#include "storm_voice.h"
#include "storm_lightning.h"
#include "dizzy_native.h"
#include "cyclops_release.h"
#include "dash_startup.h"
#include "bison_air_dash.h"
#include "bison_normals.h"
#include "akuma_native.h"
#include "frame_data_capture.h"
#include "../../../runtime/state.h"
#include <cstdlib>
#include <cstdio>
#include "../../../port/xmvsf_m68k_capture.h" // 87.472 native-frame F10 diagnostics
#include "../../../port/xmvsf_replay.h"
#include "../../../port/xmvsf_vs_handoff.h" // 87.482 original FBNeo match handoff

namespace cps2recomp {

static xmvsf_tournament::Rules tournamentRules;
static xmvsf_voice::Filter stormVoice;
static xmvsf_lightning::Rules stormLightning;
static xmvsf_cyclops::Tracker cyclopsRelease;
static xmvsf_dash::Controller dashStartup;
static xmvsf_bison_air_dash::Controller bisonAirDash;
static xmvsf_bison_normals::Frame bisonNormals;
static uint16_t BisonAirBoxRead(const Machine& m,uint32_t address,uint16_t value){
    return uint16_t(xmvsf_bison_normals::airBoxWord(m.ram.data(),address,value));
}
static xmvsf_akuma::Mechanics akumaMechanics;

// The local two-player boot owns only the board's startup controls. It
// never enables a training session, a dummy, or a four-person tag mode.
static bool localVersusBoot=false;
static unsigned localVersusBootFrames=0;
void CancelLocalVersusBoot(){
    if(localVersusBoot){localVersusBoot=false;SetFastForward(false);}
}
bool LocalVersusBooting(){return localVersusBoot;}
void StartLocalVersusBoot(Machine& machine){
    modes::End();
    EndBattle();
    EndSessionFeatures();
    SetFeatureForNow("tag_team",0);
    SetFeatureForNow("free_play",1);
    machine.Reset();
    localVersusBootFrames=0;
    localVersusBoot=true;
    SetFastForward(true);
}
static void LocalVersusBootBefore(Machine& machine){
    if(!localVersusBoot)return;
    // One pulse per native frame, NOT per SDL tick (120 native frames
    // can run in a single tick while booting).
    machine.players[0]=machine.players[1]=0;
    const unsigned joined=Ram8(xmvsf::kPlayersIn)&3u;
    const bool press=localVersusBootFrames%16u<6u;
    if(press&&joined!=3u){
        if(!Ram8(xmvsf::kFreePlay)&&Ram8(xmvsf::kCredits)<2u)machine.players[0]=kCoin;
        else if(!(joined&1u))machine.players[0]=kStart;
        else if(!(joined&2u))machine.players[1]=kStart;
    }
    ++localVersusBootFrames;
    SetFastForward(true);
}
static void LocalVersusBootAfter(){
    if(!localVersusBoot)return;
    const bool ready=Ram8(xmvsf::kPlaying)!=0&&Ram16(xmvsf::kGameStep)==xmvsf::kGameChoosing&&
        (Ram8(xmvsf::kPlayersIn)&3u)==3u&&Ram8(xmvsf::kChoosing)==1u&&
        Ram8(xmvsf::kChoosing+xmvsf::kChoosingSize)==1u;
    if(ready||localVersusBootFrames>=4000u){
        std::fprintf(stderr,"XMVSF VERSUS BOOT %s native_frames=%u\n",ready?"READY":"TIMEOUT",localVersusBootFrames);
        CancelLocalVersusBoot();
    }
}
static bool AkumaV4Live(){
    return FeatureOn("xmvsf_version4") && !marvel::ModelViewer() &&
        !modes::StageViewer() && !modes::AttractMode() &&
        Ram16(xmvsf::kGameStep)==xmvsf::kGameMatch &&
        Ram8(xmvsf::kPlaying)!=0 && Ram8(xmvsf::kFight)==xmvsf::kFighting;
}

// Storm HP grab: latest(6).xmr, 2361..2403: seven HP ticks and
// release deduct 4,4,4,5,5,4,4,2 (32 total). Victim alternates
// 2200 (hold) and 2202 (damage tick). Clamp every native B9 deduction
// in this exact linked throw, independent of randomized stun magnitude.
// Keep HP, animation, hitstop, and every other throw's stun untouched.
namespace {
struct StormGrabTick {
    unsigned before=0,id=0,pick=0;
    bool held=false,filtered=false;
};
StormGrabTick stormGrabTick[2]{};
unsigned GrabWord(const uint8_t* r,unsigned at){
    return unsigned(r[at])*256u+r[at+1];
}
bool StormGrabHeld(const uint8_t* r,unsigned side,bool release){
    const unsigned a=0x4000u+side*0x400u,v=0x4400u-side*0x400u;
    const unsigned action=GrabWord(r,a+0x60),victimAction=GrabWord(r,v+0x60);
    const unsigned source=(unsigned(r[v+0x89])<<16)|(unsigned(r[v+0x8a])<<8)|r[v+0x8b];
    return GrabWord(r,a+0x52)==4u&&GrabWord(r,a+0x40)==0x22u&&
        GrabWord(r,a+6)==4u&&GrabWord(r,a+0xa0)==0x3202u&&
        (action==0x2002u||(release&&action==0x2004u))&&
        GrabWord(r,v+6)==8u&&GrabWord(r,v+0xa0)==0x3400u&&
        (victimAction==0x2200u||victimAction==0x2202u||victimAction==0x2204u||
         (release&&victimAction==0x1c22u))&&source==(0xff0000u|a);
}
unsigned GrabStun(unsigned old,unsigned next){
    if(!old||old>60u)return next;
    // The native stun amount varies. Match a deduction, not a fixed
    // numerical award. Byte underflow also represents a deduction;
    // normal capacity restoration (50/60) must stay untouched.
    if(next<old||next>=0xf0u)return old-1u;
    return next;
}
void StormGrabStunWrite(Machine& m,uint32_t address,uint16_t& value,unsigned size){
    if(size!=1u&&size!=2u)return;
    for(unsigned side=0;side<2;++side){
        const unsigned v=0x4400u-side*0x400u;
        if(address!=(0xff0000u|v)+(size==1u?0xb9u:0xb8u))continue;
        auto& tick=stormGrabTick[side];
        const auto* ram=m.ram.data();
        if(!StormGrabHeld(ram,side,tick.held))return;
        const unsigned old=ram[v+0xb9u],next=value&255u;
        const unsigned clamped=GrabStun(old,next);
        if(clamped!=next){
            value=uint16_t((value&0xff00u)|clamped);
            tick.filtered=true;
        }
        return;
    }
}
void StormGrabBefore(Machine& m,bool enabled){
    for(unsigned side=0;side<2;++side){
        auto& tick=stormGrabTick[side];tick={};
        if(!enabled)continue;
        const unsigned v=0x4400u-side*0x400u;
        const auto* ram=m.ram.data();
        tick.held=StormGrabHeld(ram,side,false);
        tick.before=ram[v+0xb9u];
        tick.id=GrabWord(ram,v+0x52);tick.pick=ram[v+0x220]&1u;
    }
    // Selection has its own RAM override; the combat-only filter must
    // never replace it while the chooser owns the bus.
    if(enabled&&!m.selectionRamWriteOverride)
        m.selectionRamWriteOverride=&StormGrabStunWrite;
}
void StormGrabAfter(Machine& m){
    // A translated direct-RAM store may bypass the Machine bus. Also
    // cap cumulative deductions if more than one store occurred on the
    // same holding tick. A one-point result is already correct.
    for(unsigned side=0;side<2;++side){
        auto& tick=stormGrabTick[side];
        if(!tick.held||!StormGrabHeld(m.ram.data(),side,true))continue;
        const unsigned v=0x4400u-side*0x400u;
        auto* ram=m.ram.data();
        if(tick.id!=GrabWord(ram,v+0x52)||tick.pick!=(ram[v+0x220]&1u))continue;
        ram[v+0xb9u]=uint8_t(GrabStun(tick.before,ram[v+0xb9u]));
    }
    if(m.selectionRamWriteOverride==&StormGrabStunWrite)m.selectionRamWriteOverride=nullptr;
}
}

void DescribeEngine(); // engine.cpp
void RegisterCoins(); // coins.cpp
void CoinsFrame(Machine &machine);
void RegisterCheats();
void XmvsfHudCountersBefore(Machine& machine); // cheats.cpp
void XmvsfWhiffMeterBefore(bool enabled);
void XmvsfWhiffMeterAfter();
void XmvsfWhiffMeterState(Archive&);
void RegisterTitle(); // title.cpp
void TitleFrame(Machine &machine);
void RegisterBoard(); // board.cpp
void BoardBeforeFrame(Machine &machine);
void BoardState(Archive &ar);
void RegisterMusic(); // music.cpp
void RegisterModes(); // modes.cpp
void ModesState(Archive &ar);
void RegisterTraining(); // training.cpp
void CustomTrainingBefore(Machine&,uint16_t);
void CustomTrainingAfter(Machine&);
void CustomTrainingFinish(Machine&);
void CustomTrainingState(Archive&);
void RegisterChoosing(); // choosing.cpp
void RegisterColours(); // colours.cpp
void RegisterBattle(); // battle.cpp
void ChoosingBeforeFrame(Machine &machine);
void ChoosingCancelBeforeRouting(Machine &machine);
void ChoosingLayoutBeforeCpu(Machine &machine);
void ChoosingLayoutAfterFrame(Machine &machine);
void ApplySelectionPalettes(Machine &machine);
void RegisterTag(); // tag.cpp

// 001608, the game's random number: a long divs (001614, about 150 cycles), then the number kept (00161A). The board
// takes an interrupt between any two instructions, and the frame's interrupt, which asks for a random number of its own
// (00069A), often comes during the divs: it then reads the number before this one is kept. Translated code takes
// interrupts only where a block starts; a block starting after the divs (where nothing is done) lets it take this one
// where the board does, or the game's numbers part from the board's (seen at frame 5,227 of the ladder movie).
static void RandomNumberAsTheBoardDoes() {
    AddHook(HookAt(0x001618), "AfterRandomDivide", [](M68K &) { return false; });
}

void RegisterStages(); // stages.cpp

void RegisterGame() {
    DescribeEngine();
    TheGame().features.push_back({"xmvsf_version4","Game","Version 4",
        "X-Men vs. Street Fighter II gameplay patches", kFeatureOwn});
    TheGame().features.push_back({"xmvsf_tournament","Game","Tournament",
        "Confirmed heavy-hit flying-screen knockdown rules", kFeatureOwn});
    // Inverted saved setting preserves the existing default-on stun display.
    TheGame().features.push_back({"xmvsf_hide_stun","Game","Hide stun bar",
        "Hide the native resistance meter", kFeatureOwn});
    RandomNumberAsTheBoardDoes();
    RegisterModes();
    RegisterTraining();
    RegisterChoosing();
    // (the model viewer: the camera's way chosen at 070232; the characters are about twice as tall as the Alpha games')
    marvel::RegisterModel(HookAt(0x070232), 80);
    RegisterColours();
    RegisterBattle();
    // (widescreen: the camera kept between its ends at 074488, a character kept inside the picture at 010806)
    marvel::RegisterWidescreen(HookAt(0x074488), HookAt(0x010806));
    // (the routine that says whether an object is in the picture, at its test across: played wide, the wide picture's)
    AddHook(HookAt(0x001ED6), "InPicture", marvel::InPicture);
    AddHook(HookAt(0x001F40), "InPicture", marvel::InPicture);
    RegisterTag();
    RegisterCoins();
    RegisterCheats();
    RegisterTitle();
    RegisterBoard();
    RegisterMusic();
    xmvsf_dizzy::Register();
    TheGame().beforeFrame = [](Machine &machine) {
        XmvsfHudCountersBefore(machine);
        // Filter the complete register command for both Z80 and native driver.
        // Keep command/phase/address timing intact. The DSP mixer receives
        // only the transformed voice volume.
        if(machine.frame==0) stormVoice.Reset();
        machine.qsound.registerFilterUser=&machine;
        machine.qsound.registerFilter=[](void* user,uint8_t reg,uint16_t value)->uint16_t {
            const auto& m=*static_cast<Machine*>(user);
            static const bool trace=std::getenv("XMVSF_STORM_VOICE_TRACE")!=nullptr;
            return stormVoice.Transform(m.ram.data(),m.frame,
                FeatureOn("xmvsf_version4"),reg,value,trace);
        };
        stormVoice.Observe(machine.ram.data(),machine.frame,FeatureOn("xmvsf_version4"));
        machine.video.hudShockFrame = static_cast<unsigned>(machine.frame);
        machine.video.hudShockPhase = Ram8(xmvsf::kFight);
        machine.video.hudShockGameStep = Ram16(xmvsf::kGameStep);
        // Record actual host panel words before any optional tag/owner routing.
        xmvsf_f10::Capture::Get().BeforeRouting(machine);
        tag::BeforeFrame(machine);
        BoardBeforeFrame(machine);
        ChoosingBeforeFrame(machine);
        marvel::WidescreenBeforeFrame(machine);
        const uint16_t physicalP1=machine.players[0];
        ChoosingCancelBeforeRouting(machine);
        session::BeforeFrame(machine);
        CustomTrainingBefore(machine,physicalP1);
        LocalVersusBootBefore(machine);
        ChoosingLayoutBeforeCpu(machine); // after ownership handoff, before native CPU selection
        xmvsf_f10::Capture::Get().AfterRouting(machine);
        modes::BeforeFrame(machine);
        BattleBeforeFrame(machine);
        colours::BeforeFrame(machine);
        ApplySelectionPalettes(machine);
        marvel::ModelBeforeFrame(machine);
        xmvsf_dizzy::Before(machine);
        xmvsf_frames::Before(machine);
        akumaMechanics.before(machine.ram.data(),machine.cpu.rom,machine.cpu.romSize,
            static_cast<unsigned>(machine.frame+1),AkumaV4Live());
        bisonAirDash.before(machine.ram.data(),machine.cpu.rom,machine.cpu.romSize,
            machine.players[0],machine.players[1],AkumaV4Live(),
            bisonNormals.chainReady(machine.ram.data(),0),bisonNormals.chainReady(machine.ram.data(),1));
        machine.programDataWordFilter=AkumaV4Live()?&BisonAirBoxRead:nullptr;
        bisonNormals.before(machine.ram.data(),machine.cpu.rom,machine.cpu.romSize,
            machine.players[0],machine.players[1],AkumaV4Live());
        xmvsf_fx::Begin(machine); // presentation observer, no guest writes
        XmvsfWhiffMeterBefore(AkumaV4Live());
        StormGrabBefore(machine,AkumaV4Live());
        xmvsf_f10::Capture::Get().BeforeCpu(machine);
    };
    // (the training aids see what the frame did before the cheats put things back)
    TheGame().frame = [](Machine &machine) {
        machine.video.hudShockFrame = static_cast<unsigned>(machine.frame);
        machine.video.hudShockPhase = Ram8(xmvsf::kFight);
        machine.video.hudShockGameStep = Ram16(xmvsf::kGameStep);
        xmvsf_vs::Current().Observe(Ram16(xmvsf::kGameStep),
            Ram8(xmvsf::kChoosing),
            Ram8(xmvsf::kChoosing + xmvsf::kChoosingSize),
            Ram8(xmvsf::kFight), static_cast<unsigned>(machine.frame),
            Ram8(xmvsf::kPlaying) != 0 && machine.video.hudShock);
        bisonNormals.after(machine.ram.data()); // native hitstop reaction / SJ contact ledger
        bisonAirDash.after(machine.ram.data()); // preserve native dash-only floor hold
        StormGrabAfter(machine); // before the native dizzy/replay observers
        xmvsf_fx::End(machine); // committed events before any gauge refund/refill
        XmvsfWhiffMeterAfter(); // before replay, HUD and training refill
        stormLightning.Frame(machine.ram.data(),AkumaV4Live());
        xmvsf_frames::After(machine); // sample native results before training and V4 host writes
        akumaMechanics.after(machine.ram.data(),machine.cpu.rom,machine.cpu.romSize,
            static_cast<unsigned>(machine.frame),AkumaV4Live());
        xmvsf_dizzy::After(machine); // native dizzy lock before Tournament knockdowns
        cyclopsRelease.frame(static_cast<unsigned>(machine.frame), machine.ram.data(),
            FeatureOn("xmvsf_version4") && !marvel::ModelViewer() &&
            !modes::StageViewer() && !modes::AttractMode() &&
            Ram16(xmvsf::kGameStep)==xmvsf::kGameMatch && Ram8(xmvsf::kPlaying)!=0);
        dashStartup.frame(static_cast<unsigned>(machine.frame), machine.ram.data(),
            FeatureOn("xmvsf_version4") && !marvel::ModelViewer() &&
            !modes::StageViewer() && !modes::AttractMode() &&
            Ram16(xmvsf::kGameStep)==xmvsf::kGameMatch && Ram8(xmvsf::kPlaying)!=0);
        // Native CPU has finished the hit. Sample the real routed buttons
        // (bits 4..9, LP MP HP LK MK HK) before training/mode processing.
        tournamentRules.Frame(machine.ram.data(),
            (machine.players[0] >> 4) & 63u,(machine.players[1] >> 4) & 63u,
            FeatureOn("xmvsf_tournament") && !marvel::ModelViewer() &&
                !modes::StageViewer() && !modes::AttractMode(),
            Ram8(xmvsf::kFight)==xmvsf::kFighting &&
                Ram16(xmvsf::kGameStep)==xmvsf::kGameMatch &&
                Ram8(xmvsf::kPlaying)!=0);
        bisonAirDash.restore(machine.players[0],machine.players[1]);
        xmvsf_replay::Current().State(machine);
        xmvsf_f10::Capture::Get().AfterFrame(machine);
        ChoosingLayoutAfterFrame(machine); // ROM has written cursor; restore source-grid preview
        LocalVersusBootAfter(); // stop the fast-forward slice at the first fully ready native selector
        session::Frame(machine);
        CustomTrainingAfter(machine);
        modes::Frame(machine);
        BattleFrame(machine);
        marvel::ModelFrame(machine);
        TitleFrame(machine);
        CoinsFrame(machine);
        tag::Frame(machine);
        CustomTrainingFinish(machine);
    };
    // (what the sources keep between frames, with save states and run-ahead's frames taken back)
    TheGame().state = [](Archive &ar) {
        BoardState(ar);
        ar.Pod(tournamentRules); // deterministic connected-hit history on rollback
        ar.Pod(stormVoice); // sample ownership and bounded attack history
        ar.Pod(xmvsf_dizzy::resistance);
        ar.Pod(xmvsf_dizzy::popExit);
        ar.Pod(cyclopsRelease); // rollback-safe per-throw controller and frame clock
        CustomTrainingState(ar);
        ar.Pod(dashStartup); // rollback-safe native dash-entry tracking
        akumaMechanics.serialize(ar); // rollback-safe Akuma move/projectile history
        constexpr uint32_t bisonDashMark=0x42414432u,oldBisonDashMark=0x42414431u;
        if(ar.Saving()||ar.NextMark(bisonDashMark)){
            ar.Mark(bisonDashMark);ar.Pod(bisonAirDash);
        }else {
            bisonAirDash={};
            if(ar.NextMark(oldBisonDashMark)){
                ar.Mark(oldBisonDashMark);
                xmvsf_bison_air_dash::LegacyController old{};
                ar.Pod(old);
            }
        }
        constexpr uint32_t bisonNormalsMark=0x424e5233u,bisonNormalsMark2=0x424e5232u,oldBisonNormalsMark=0x424e5231u;
        if(ar.Saving()||ar.NextMark(bisonNormalsMark)){
            ar.Mark(bisonNormalsMark);ar.Pod(bisonNormals);
        }else {
            bisonNormals={};
            if(ar.NextMark(bisonNormalsMark2)){
                ar.Mark(bisonNormalsMark2);
                xmvsf_bison_normals::LegacyFrame2 old{};
                ar.Pod(old);
                for(unsigned s=0;s<2;++s){
                    bisonNormals.lanes[s]=old.lanes[s];
                    bisonNormals.launcher[s]=old.launcher[s];
                }
            }else if(ar.NextMark(oldBisonNormalsMark)){
                ar.Mark(oldBisonNormalsMark);
                xmvsf_bison_normals::LegacyFrame old{};
                ar.Pod(old);
                for(unsigned s=0;s<2;++s)bisonNormals.lanes[s]=old.lanes[s];
            }
        }
        XmvsfWhiffMeterState(ar); // preserve deferred contact awards through rollback
        constexpr uint32_t lightningMark=0x4c495434u;
        if(ar.Saving()||ar.NextMark(lightningMark)){
            ar.Mark(lightningMark);ar.Pod(stormLightning);
        }else stormLightning={};
        session::State(ar);
        modes::State(ar);
        ModesState(ar);
        BattleState(ar);
        marvel::ModelState(ar);
        marvel::WidescreenState(ar);
    };
    // (run-ahead: not in the modes, whose workings a save state does not wholly hold)
    // The custom selector owns A/B edges and frozen committed IDs outside
    // M68K save-state RAM. Never let speculative frames consume an A or B
    // press ahead of the frame the player actually sees.
    TheGame().noRunAhead = [] {
        const bool selecting = Ram8(xmvsf::kPlaying) != 0 &&
                               Ram16(xmvsf::kGameStep) == xmvsf::kGameChoosing;
        const unsigned step=Ram16(xmvsf::kGameStep);
        // Show the native VS and match-setup frames, not a speculative
        // picture from the following combat phase.
        const bool versus=Ram8(xmvsf::kPlaying)!=0 && step>=5u && step<=8u &&
                          Ram8(xmvsf::kFight)<8u;
        return localVersusBoot || xmvsf_replay::Current().Active() || selecting || versus || (session::InSession()&&xmvsf_frames::enabled()) || modes::AttractMode() || modes::StageViewer() ||
               BattleMode() || marvel::ModelViewer();
    };
    // With the arcade timing, the game's own code runs in place of the rewrites but where they carry what the port adds
    TheGame().rewritesNeeded = [] {
        return session::InSession() || modes::AttractMode() || modes::StageViewer() || BattleMode() || marvel::ModelViewer() || marvel::WidePlay() ||
               FeatureOn("widescreen");
    };
    // Its own, never set for the other games by the collection's launcher: Damage level has other choices in the Alpha
    // games (Low, Medium, Normal, High); the best scores and the animations are this game's
    OwnFeatures({"board_damage", "survival_best", "ringout_best", "model_animation", "colours_animation"});
    // Other games' stages: last, as it goes around the frame's callbacks and the state's (stages.cpp)
    RegisterStages();
}

} // namespace cps2recomp
