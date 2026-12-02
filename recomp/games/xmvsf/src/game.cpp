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
#include "tournament.h"
#include "storm_voice.h"
#include "storm_lightning.h"
#include "dizzy_native.h"
#include "cyclops_release.h"
#include "dash_startup.h"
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
        XmvsfWhiffMeterBefore(AkumaV4Live());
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
