// XMVSF 87.487: calibrated VS +180f full-HUD timing; F10 diagnostic only,
// shared by native game frames and SDL3. No ROM, input or timing writes.
#pragma once
#include "../../dev/stable/buildtree/src/burner/sdl/xm20_vs_early_phase.h"
#include "../../dev/stable/buildtree/src/burn/drv/capcom/xmvsf_stage87_392_hud_shock.h"
#include <cstdint>
namespace cps2recomp::xmvsf_vs {
// The uploaded F10 capture only states when the debugger was pressed
// (native frame 1451). It does NOT contain the earlier versus PCM
// timestamp, so the precise relative delay is not derivable from it.
// Keep the original FBNeo audio timeline until a paired timestamp exists.
struct CombatHudClock {
    bool firstInkSeen = false;
    unsigned firstInkFrame = 0u;

    void Reset() {
        firstInkSeen = false;
        firstInkFrame = 0u;
    }
    void NativeInk(unsigned phase, unsigned frame) {
        if (phase != 8u || firstInkSeen ||
            !XM87392::timeline().primed) return;
        firstInkSeen = true;
        firstInkFrame = frame;
        std::fprintf(stderr,
            "XMVSF 87.485 HUD_COMBAT_FIRST_INK frame=%u\n", frame);
    }
    // Captured in one session: first VS PCM at frame 910, user-marked
    // intended shock at frame 1090. The delay is RELATIVE to the real
    // VS PCM start, not tied to F10 or to absolute frame 1090.
    static constexpr unsigned kSongToShockFrames = 180u;
    unsigned Step(unsigned phase, unsigned frame) const {
        const auto &clock = XM87392::timeline();
        if (!clock.primed) return XM87392::RevealFrames;
        // All native top-HUD sources are completely concealed beforehand.
        if (phase != 8u || !firstInkSeen || !clock.armed)
            return 0u;
        unsigned due = clock.start + kSongToShockFrames;
        // If graphics become drawable late, conceal their first frame.
        if (firstInkFrame >= due) due = firstInkFrame + 1u;
        if (frame < due) return 0u;
        const unsigned step = frame - due + 1u;
        return step < XM87392::RevealFrames
            ? step : XM87392::RevealFrames;
    }
};
inline CombatHudClock &CombatHud() {
    static CombatHudClock value;
    return value;
}
// Only used for source identity: FF5104 is the recorded native gameplay
// step (0008 during F10); FF5000 is a DIFFERENT byte and must never be
// silently conflated with it. Keep the transition's strict classifier.
inline int HudObjectPhase(int phase, unsigned nativeGameStep) {
    return nativeGameStep == 8u ? 8 : phase;
}
// Replacement HUD removal must be based on verified original HUD sources,
// never the legacy shock's upper-screen/priority/size heuristic.
// Unknown OAM remains visible: a jumping fighter or effect can use the
// exact same priority and screen coordinates as an original HUD object.
inline bool ReplacedHudSource(int phase,unsigned priority,unsigned palette,
                              unsigned tile,int x,int y,unsigned across,unsigned down) {
    if (!XM87392::Timeline::mayMaskNativeHud(phase) || !across || !down ||
        x>=384 || x+int(across*16u)<=0) return false;
    // Keep the verified transition-only rule outside actual combat.
    if (phase!=8)
        return XM87392::verifiedTransitionHud(priority,palette,tile,x,y,across,down);
    if (priority==0u)
        return XM87392::verifiedTransitionHud(priority,palette,tile,x,y,across,down);
    if (priority!=7u) return false;
    // Captured from both OAM banks in 1477 gameplay frames:
    // latest.xmr, latest(1).xmr, latest(2).xmr and 142948 capture.
    // Match the original screen-fixed HUD entry shapes AND atlas families.
    // In particular, a generic priority-7 sprite is never a HUD source.
    const auto in=[tile](unsigned lo,unsigned hi){return tile>=lo && tile<=hi;};
    const auto one=[&](unsigned p){return across==1u && down==1u && palette==p;};
    // Health and damage strips, including animated tails and empty tiles.
    if (across==1u && down==1u && (palette==2u || palette==4u)) {
        const bool row=(y==20 && x>=16 && x<=352 && (x%16)==0) ||
                       (y==32 && ((x>=5 && x<=149 && (x-5)%16==0) ||
                                  (x>=219 && x<=363 && (x-219)%16==0)));
        if (row && (in(0x15961u,0x15a03u) || tile==0x15420u ||
                    in(0x15d49u,0x15d4au))) return true;
    }
    // KO plate, animated timer frame, digits and little lower lettering.
    if (one(3u)) {
        if (y==0 && ((x==176 && tile==0x15ba9u) ||
                     (x==192 && tile==0x15baau))) return true;
        if ((y==12 || y==28) && (x==168 || x==184 || x==200) &&
            in(0x15b4cu,0x15b75u)) return true;
        if (y==36 && (x==177 || x==193) && in(0x15b9fu,0x15ba8u))
            return true;
    }
    // Portrait frames: the same three 16x32 objects on each side,
    // with the native two staggered screen-space rows.
    if (across==1u && down==2u && palette==2u && in(0x15c19u,0x15c1bu)) {
        const int k=int(tile-0x15c19u);
        if ((y==-2 && (x==-12+16*k || x==380-16*k)) ||
            (y==8 && (x==-18+16*k || x==386-16*k))) return true;
    }
    // Portrait ink: native character atlas, fixed three entry columns.
    if (across==1u && down==2u && y==8 &&
        in(0x15bb0u,0x15c18u) &&
        ((palette==12u && (x==-18 || x==-2 || x==14)) ||
         (palette==15u && (x==386 || x==370 || x==354)))) return true;
    // Character names: the dedicated native name atlas, not a list of
    // observed character-specific widths or right-alignment endpoints.
    // Names may be one tile, split blocks, or have different padding.
    // Retain the HUD text rows and atlas identity; never filter a generic
    // combat sprite merely because it overlaps those screen coordinates.
    if (down==1u && across<=9u && (palette==2u || palette==4u) &&
        in(0x15c1cu,0x15d48u) && (y==16 || y==30)) return true;
    // Replay 16450..16549: original packed score digits use the
    // palette-0 one-tile digit atlas on the topmost HUD row.
    if(one(0u)&&y==0&&in(0x15640u,0x15649u)&&x>=0&&x<384)return true;
    // Training top labels and the two bottom edge-of-portrait blank tiles.
    if (palette==0u && y==0 && across==5u && down==1u &&
        tile==0x1564au && (x==48 || x==240)) return true;
    if (one(0u) && y==40 && tile==0x15420u && (x==0 || x==352))
        return true;
    // Same verified native recovery source as Video::PaintRecoverySparkles.
    return palette==10u && across==2u && down==2u &&
        in(0x3f6d0u,0x3f6fcu) && x>=-16 && (y==6 || y==18);
}
// Keep the original shock geometry, but require an actual native HUD
// graphics family before its broad grouping can suppress anything.
// Combat sparks and fighters elsewhere in the atlas are not HUD objects.
inline bool AuthoredHudSource(int phase,unsigned priority,unsigned palette,
                             unsigned tile,int x,int y,unsigned wide,unsigned tall,bool scenery){
    if(scenery)return false;
    if(ReplacedHudSource(phase,priority,palette,tile,x,y,wide,tall))return true;
    if(phase!=8||priority!=7u)return false;
    const bool panelAtlas=tile>=0x15400u&&tile<=0x15d4au&&palette<=4u;
    const bool faceAtlas=tile>=0x15bb0u&&tile<=0x15c1bu&&palette>=0x0cu&&palette<=0x17u;
    return (panelAtlas||faceAtlas)&&XM87392::objectForPhase(phase,priority,palette,tile,x,y,wide,tall,false,false);
}
// Bottom meter source identities from both OAM banks of the cave replay
// (812 combat frames). Restrict to the meter rows, exact grid positions,
// priorities, palettes and dedicated atlas bands. Never mask scenery.
inline bool HyperHudSource(int phase,unsigned priority,unsigned palette,
                           unsigned tile,int x,int y,unsigned wide,unsigned tall,bool scenery){
    if(scenery||phase!=8||priority!=7u||tall!=1u)return false;
    if(wide==1u&&y==200&&x>=24&&x<=344&&(x-24)%16==0){
        if(palette==3u)return tile>=0x15a49u&&tile<=0x15a4eu;
        if(palette==2u)return tile==0x15420u||
                              (tile>=0x15800u&&tile<=0x15960u)||
                              (tile>=0x15a04u&&tile<=0x15a48u);
    }
    // Level glyph and shadow: two 16x16 tiles at the two outside edges.
    // Replay 3176..3858 confirms palette 1 for level zero, including
    // 15B20 at y192 and 15B22 at y200, independently of palette 2.
    if(wide!=2u)return false;
    const bool upper=y==192&&(x==8||x==344);
    const bool lower=y==200&&(x==12||x==348);
    // Replay 1075..1990: P2 has its own mirrored zero atlas.
    if(palette==1u)return
        (y==192&&((x==8&&tile==0x15b20u)||(x==344&&tile==0x15b36u)))||
        (y==200&&((x==12&&tile==0x15b22u)||(x==348&&tile==0x15b38u)));
    return palette==2u&&tile>=0x15b00u&&tile<=0x15b4bu&&(upper||lower);
}
inline unsigned HudStep(unsigned phase, unsigned frame) {
    return CombatHud().Step(phase, frame);
}
inline void NoteCombatHudInk(unsigned phase, unsigned frame) {
    CombatHud().NativeInk(phase, frame);
}

// The native game step can become 08 while FF5000 still holds the
// previous match's 12h result/transition state. That is a new matchup,
// not a live round. Captured 15666 -> 15667 -> 15669 (12h -> 00h).
inline constexpr bool AuthoredHudPhase(unsigned phase){
    return phase>=6u&&phase<0x12u;
}
inline constexpr bool VersusCuePhase(unsigned fight){
    return fight<=8u||fight==0x12u;
}
struct State {
    XM20VsEarly::Gate gate{};
    unsigned previousStep = ~0u;
    std::uint64_t sequence = 0;

    // The frontend sees the actual published VS raster while step is
    // still 04. Share the existing one-shot gate with match-setup fallback.
    void BeginVersus(unsigned frame){
        CombatHud().Reset();
        auto& hud=XM87392::timeline();
        hud.primed=false;hud.armed=false;
        hud.prepareForSong(frame);
        gate.fired=true;
        ++sequence;
    }
    void PublishedVersus(unsigned frame){
        if(!gate.fired)BeginVersus(frame);
    }

    void Observe(unsigned step, unsigned p1, unsigned p2,
                 unsigned fight, unsigned frame, bool active) {
        auto &hud = XM87392::timeline();
        if (!active) {
            gate = {};
            previousStep = ~0u;
            CombatHud().Reset();
            hud.observe(fight, frame, false);
            return;
        }
        if (step == 4u && previousStep != 4u) gate = {};
        previousStep = step;
        if (frame < hud.lastFrame || fight == 0x0au || fight == 0x0cu)
            CombatHud().Reset();
        hud.observe(fight, frame, true);
        const auto event = gate.observe(step, p1, p2);
        // Exactly FBNeo Stage87.399: do not fire on the last select
        // button, nor when combat has already started.
        if (VersusCuePhase(fight) && (event == XM20VsEarly::VS_SCREEN_EDGE ||
                            event == XM20VsEarly::MATCH_SETUP_EDGE)) {
            BeginVersus(frame);
        }
    }
};
inline State &Current() {
    static State value;
    return value;
}
} // namespace cps2recomp::xmvsf_vs
