// XMVSF 87.487: calibrated automatic reveal at VS PCM +180 emu frames.
// F10 is a read-only marker and is NEVER a runtime shock trigger.
#include "../../recomp/port/xmvsf_vs_handoff.h"
#include "../../recomp/port/xmvsf_versus_audio.h"
#include "../../recomp/video/xmvsf_stun_depth.h"
#include <cassert>
static_assert(sizeof(port::xmvsf_home::VersusAudio) > 0);
int main() {
    auto &clock = XM87392::timeline();
    clock.reset();
    cps2recomp::xmvsf_vs::State state;
    using namespace cps2recomp::xmvsf_vs;
    state.Observe(4, 2, 2, 2, 900, true);
    assert(state.sequence == 0);
    state.Observe(5, 7, 7, 2, 901, true);
    assert(state.sequence == 1 && clock.primed);
    // Observed calibration is FF5104=0008 and FF5000=04. The second
    // byte may still be 04 when the marked automatic shock should start.
    state.Observe(8, 7, 7, 4, 910, true);
    assert(state.sequence == 1);
    clock.startWithSong(1, 910);
    clock.noteHudSource(916);
    assert(clock.step(1029) == 0);
    assert(clock.step(1030) == 1); // legacy 120f clock, not our chosen cue
    assert(clock.step(1059) == 30);
    assert(HudStep(2, 1090) == 0);
    assert(HudStep(6, 1090) == 0);
    assert(HudStep(8, 915) == 0);
    NoteCombatHudInk(2, 915);
    assert(!CombatHud().firstInkSeen);
    NoteCombatHudInk(8, 916);
    assert(CombatHud().firstInkSeen && CombatHud().firstInkFrame == 916);
    assert(HudStep(8, 916) == 0);
    assert(HudStep(8, 1029) == 0);
    assert(HudStep(8, 1030) == 0);
    assert(HudStep(8, 1089) == 0); // entire native HUD concealed
    assert(HudStep(8, 1090) == 1); // EXACT user-marked instant
    assert(HudStep(8, 1091) == 2);
    assert(HudStep(8, 1104) == 15);
    assert(HudStep(8, 1119) == 30);
    // FBNeo full upper-HUD classification for recorded native game step
    // even if FF5000 remains 04; non-HP tiles are included in the mask.
    assert(HudObjectPhase(4, 8) == 8);
    assert(HudObjectPhase(2, 8) == 8);
    assert(HudObjectPhase(4, 4) == 4);
    assert(XM87392::objectForPhase(
        HudObjectPhase(4, 8), 7, 3, 0x15BA9, 176, 0, 1, 1, false, false));
    assert(!XM87392::objectForPhase(
        HudObjectPhase(4, 4), 7, 3, 0x15BA9, 176, 0, 1, 1, false, false));
    assert(XM87392::verifiedTransitionHud(7, 2, 0x159B5, 144, 20, 1, 1));
    assert(!XM87392::verifiedTransitionHud(7, 3, 0x15BA9, 176, 0, 1, 1));
    // The authored HUD may suppress only documented native HUD sources.
    assert(ReplacedHudSource(8, 7, 2, 0x159B5, 144, 20, 1, 1));
    assert(ReplacedHudSource(8, 0, 1, 87808, 176, 20, 2, 2));
    assert(ReplacedHudSource(8, 7, 10, 0x3f6d0, 100, 6, 2, 2));
    // The replay now proves this exact object is the original KO plate.
    assert(ReplacedHudSource(8, 7, 3, 0x15BA9, 176, 0, 1, 1));
    assert(!ReplacedHudSource(8, 7, 3, 0x15BA9, 176, 1, 1, 1));
    assert(ReplacedHudSource(8, 7, 3, 0x15b60, 184, 12, 1, 1));
    assert(ReplacedHudSource(8, 7, 2, 0x15c1a, -2, 8, 1, 2));
    assert(ReplacedHudSource(8, 7, 15, 0x15bd3, 370, 8, 1, 2));
    assert(ReplacedHudSource(8, 7, 4, 0x15c37, 276, 16, 4, 1));
    assert(ReplacedHudSource(8, 7, 4, 0x15c37, 292, 16, 3, 1));
    assert(ReplacedHudSource(8, 7, 4, 0x15c37, 324, 30, 1, 1));
    assert(ReplacedHudSource(8, 7, 2, 0x15d48, 34, 16, 2, 1));
    assert(!ReplacedHudSource(8, 7, 4, 0x20000, 292, 16, 3, 1));
    assert(ReplacedHudSource(8, 7, 0, 0x1564a, 48, 0, 5, 1));
    // Native score digits underneath authored NEW HERO / score.
    assert(ReplacedHudSource(8,7,0,0x15641,86,0,1,1));
    assert(ReplacedHudSource(8,7,0,0x15647,106,0,1,1));
    assert(!ReplacedHudSource(8,7,0,0x15647,106,16,1,1));
    assert(!ReplacedHudSource(8,7,12,0x15647,106,0,1,1));
    assert(ReplacedHudSource(8, 7, 4, 0x15d4a, 336, 20, 1, 1));
    assert(!ReplacedHudSource(8, 7, 4, 0x15c37, 276, 17, 4, 1));
    assert(!ReplacedHudSource(8, 7, 2, 0x1c60a, 16, 20, 4, 3));
    assert(!ReplacedHudSource(8, 7, 2, 0x20000, 144, 20, 4, 5));
    assert(!ReplacedHudSource(8, 7, 10, 0x3f6d0, 100, 7, 2, 2));
    assert(!ReplacedHudSource(0, 7, 2, 0x159B5, 144, 20, 1, 1));
    // Small high-priority effect OAM in the HUD band is not panel ink.
    assert(!AuthoredHudSource(8,7,9,0x20000,144,20,2,2,false));
    assert(!AuthoredHudSource(8,7,12,0x20000,144,20,4,5,false));
    assert(AuthoredHudSource(8,7,4,0x15c37,292,16,3,1,false));
    assert(!AuthoredHudSource(8,7,4,0x15c37,292,16,3,1,true));
    // Observed native gauge sources, both sides, and non-meter exclusions.
    assert(HyperHudSource(8,7,3,0x15a49,24,200,1,1,false));
    assert(HyperHudSource(8,7,2,0x158c8,344,200,1,1,false));
    assert(HyperHudSource(8,7,2,0x15b20,8,192,2,1,false));
    assert(HyperHudSource(8,7,2,0x15b3e,348,200,2,1,false));
    // Replay 3176..3858: previously omitted empty strip and zero glyph.
    assert(HyperHudSource(8,7,2,0x15420,24,200,1,1,false));
    assert(HyperHudSource(8,7,2,0x15420,344,200,1,1,false));
    assert(HyperHudSource(8,7,1,0x15b20,8,192,2,1,false));
    assert(HyperHudSource(8,7,1,0x15b22,12,200,2,1,false));
    // Replay 1075..1990: P2 uses distinct glyph tiles.
    assert(HyperHudSource(8,7,1,0x15b36,344,192,2,1,false));
    assert(HyperHudSource(8,7,1,0x15b38,348,200,2,1,false));
    assert(!HyperHudSource(8,7,1,0x15b20,344,192,2,1,false));
    assert(!HyperHudSource(8,7,1,0x15b36,8,192,2,1,false));
    assert(!HyperHudSource(8,7,1,0x15b20,8,191,2,1,false));
    assert(!HyperHudSource(8,7,2,0x15420,24,200,1,1,true));
    assert(!HyperHudSource(8,7,2,0x15420,24,20,1,1,false));
    assert(!HyperHudSource(8,7,0x19,0x1ad50,24,200,1,1,true));
    assert(!HyperHudSource(8,7,2,0x158c8,25,200,1,1,false));
    assert(!HyperHudSource(8,7,2,0x158c8,24,200,1,1,true));
    assert(!HyperHudSource(4,7,2,0x158c8,24,200,1,1,false));
    using namespace cps2recomp::stun_depth;
    assert(ActorObject(0,9,false)&&ActorObject(1,0x19,false));
    for(unsigned priority=0;priority<8;++priority) {
        assert(ActorObject(priority,0x0c,false));
        assert(ActorObject(priority,0x17,false));
        assert(!ActorObject(priority,0x1a,true));
        assert(!ActorObject(priority,0x18,true));
        assert(Object(priority)==(priority>=5));
    }
    assert(Scenery(7,0x1c60a,0x18,true));
    assert(Scenery(7,109000,25,false));
    assert(Scenery(7,0x20000,0x1a,false));
    assert(!Scenery(7,0x20000,0x0c,false));
    assert(!ActorObject(7,0x18,Scenery(7,0x1c60a,0x18,true)));
    assert(ActorObject(7,0x18,false));
    state.Observe(8, 7, 7, 0x0a, 1140, true);
    assert(!CombatHud().firstInkSeen && !clock.primed);
    state.Observe(4, 2, 2, 2, 1200, true);
    state.Observe(5, 7, 7, 2, 1201, true);
    assert(state.sequence == 2);
    assert(HudStep(8, 1202) == 0);
    // Replay 15477..15922: later Arcade matchup retains fight=12h
    // through its native VS and the first two match-setup frames.
    state.Observe(8,7,7,8,1400,true);
    state.Observe(4,0,0,0x12,15477,true);
    state.Observe(4,0,0,0x12,15666,true);
    assert(state.sequence==2);
    state.Observe(8,0,0,0x12,15667,true);
    assert(state.sequence==3&&clock.primed&&!clock.armed);
    assert(!AuthoredHudPhase(0x12));
    assert(!AuthoredHudPhase(0));
    assert(!AuthoredHudPhase(2));
    assert(!AuthoredHudPhase(4));
    assert(AuthoredHudPhase(6)&&AuthoredHudPhase(8)&&AuthoredHudPhase(0x0a));
    assert(HudStep(8,15667)==0);
    clock.startWithSong(3,15667);
    state.Observe(8,0,0,0x12,15668,true);
    state.Observe(8,0,0,0,15669,true);
    assert(state.sequence==3&&HudStep(8,15669)==0);
    NoteCombatHudInk(8,15736);
    assert(HudStep(8,15846)==0);
    assert(HudStep(8,15847)==1);
    // New challenger: FF5000 remains 08h through selection and VS wipe.
    state.Observe(8,7,7,8,16000,true);
    state.Observe(4,0,1,8,16100,true);
    state.Observe(4,0,7,8,16423,true);
    assert(state.sequence==3); // no song on the presentation-only wipe
    state.Observe(8,0,7,8,16471,true);
    assert(state.sequence==4&&clock.primed&&!clock.armed);
    state.Observe(8,0,7,0,16473,true);
    assert(state.sequence==4); // stale 08 does not reject or repeat the cue
    // latest(3).xmr: ordinary Arcade. The visual wipe publishes at
    // 570, step 08 at 639, first drawable authored HUD at 822.
    clock.reset();
    State ordinary;
    ordinary.Observe(4,7,0,0,568,true);
    ordinary.Observe(4,7,0,0,570,true);
    assert(ordinary.sequence==0);
    ordinary.Observe(4,7,0,0,638,true);
    ordinary.Observe(8,7,0,0,639,true);
    assert(ordinary.sequence==1&&clock.primed);
    clock.startWithSong(1,639);
    ordinary.Observe(8,7,0,4,719,true);
    assert(!CombatHud().firstInkSeen&&HudStep(8,819)==0);
    assert(HudStep(8,821)==0);
    ordinary.Observe(8,7,0,6,822,true);
    NoteCombatHudInk(8,822);
    assert(HudStep(8,822)==0);
    assert(HudStep(8,823)==1);
    assert(HudStep(8,837)==15);
    assert(HudStep(8,852)==30);
    assert(!XM87392::visible(0, 0, 0));
    assert(XM87392::visible(0, 0, 30));
    return 0;
}
