// Native M68K selection RAM write translation for the new 18-slot layout.
// Operates at the original write boundary, BEFORE native logic reads its
// selected ID again; not a post-frame cosmetic correction.
#pragma once
#include <array>
#include <cstdint>
#include <cstddef>
#include "xmvsf_character_select_layout.h"

namespace port::xmvsf_select {

inline constexpr uint16_t RewriteNativeSelectionWrite(
    uint32_t address, uint16_t value, unsigned bytes,
    const std::array<uint16_t, 2> &selected,
    const std::array<uint8_t, 2> &accepted) {
    if (bytes != 1u && bytes != 2u) return value;
    address &= 0xFFFFFFu;
    for (unsigned n = 0; n < 2u; ++n) {
        const uint32_t cursor = 0xFF518Cu + n * 0x20u;
        const uint32_t firstPick = 0xFF50B0u + n * 4u;
        const uint32_t pendingPick = firstPick + 2u * accepted[n];
        bool rewrite = (accepted[n] < 2u &&
                         (address == cursor || address == cursor + 1u));
        // P1 first/second and P2 first/second; never change a previously
        // committed partner again when the ROM refreshes its RAM.
        if (accepted[n] < 2u &&
            (address == pendingPick || address == pendingPick + 1u))
            rewrite = true;
        if (!rewrite) continue;
        if (bytes == 2u) return selected[n];
        return static_cast<uint16_t>((address & 1u) != 0u
            ? selected[n] & 0xFFu : selected[n] >> 8u);
    }
    return value;
}

// 87.518: One character, one voice. The canonical command is IN THE
// SAME RECORD as its character ROM ID and portrait, never computed from
// P1/P2 ownership, team slot, original ROM cursor or sound source bank.
inline constexpr std::uint16_t NativeCharacterVoice(std::uint16_t id) {
    const int slot = Find(id);
    return slot < 0 ? 0xFFFFu :
        kSlots[static_cast<unsigned>(slot)].nameVoice;
}

// An alternate Chun-Li portrait speaks Chun-Li's recorded name; both
// records explicitly contain AB. This helper remains for legacy checks.
inline constexpr std::uint16_t CharacterVoiceIdentity(std::uint16_t id) {
    return id == 0x24u ? 0x16u : id;
}

inline bool SelectionSoundEnvelope(const std::uint8_t *p, unsigned kind) {
    if (!p || p[0] || p[1] || p[4] || p[5] ||
        p[6] != kind || p[7]) return false;
    for (unsigned i = 8u; i < 16u; ++i)
        if (p[i]) return false;
    return true;
}

// 87.519: character-name command IDs A0..B3 and C0..D3 were captured
// in the guest's ORIGINAL FF2648 sound ring. They are NOT proved to be
// the byte layout used at 618000 by the sound CPU. Do NOT bypass the
// game's native sound-request transfer with LeaveSoundRequest.
//
// Instead rewrite the one-byte character-name command when the ROM
// WRITES it into a 16-byte FF2648 ring entry, before the ROM's own
// transfer routine consumes it. The source command family tells us
// which selecting side produced the request, never which recording to
// play. Both sides are rewritten to the SAME canonical A-family code
// obtained from their selected ROM character ID.
inline std::uint16_t RewriteSelectionNameRingWrite(
    std::uint32_t address, std::uint16_t value, unsigned bytes,
    const std::uint8_t *ram, std::size_t ramSize,
    const std::array<std::uint16_t, 2> &selected) {
    if (!ram || ramSize < 0x10000u ||
        (bytes != 1u && bytes != 2u)) return value;
    address &= 0xFFFFFFu;
    if (address < 0xFF2648u || address >= 0xFF2A48u)
        return value;
    const unsigned offset = address - 0xFF2648u;
    if (bytes == 1u && (offset & 15u) != 3u) return value;
    if (bytes == 2u && (offset & 15u) != 2u) return value;
    const unsigned native = value & 0xFFu;
    // Native first/second P1 sound sources can include B3 even when
    // the custom grid contains no B3 recording. The source is not an
    // authority for the resulting character voice.
    const unsigned side =
        native >= 0xA0u && native <= 0xB3u ? 0u :
        native >= 0xC0u && native <= 0xD3u ? 1u : 2u;
    if (side >= 2u) return value;
    // The high byte belongs to the 16-bit sound code. 03BB and
    // similar character-owned sprite commands are NOT announcements.
    if (bytes == 2u) {
        if ((value & 0xFF00u) != 0u) return value;
    } else if (ram[0x2648u + offset - 1u] != 0u) {
        return value;
    }
    const std::uint16_t name = NativeCharacterVoice(selected[side]);
    if (name == 0xFFFFu) return value;
    return static_cast<std::uint16_t>((value & 0xFF00u) | name);
}


// The byte-write filter alone cannot see every queued voice: the guest may
// assemble or copy a complete request in RAM before advancing FF2642.
// Inspect COMPLETED 16-byte requests at the native queue commit boundary,
// before the ROM consumes them. The original A/B or C/D-family code still
// identifies the player; only then is it replaced with that player's
// custom selector's canonical voice. Never rescan a rewritten entry as if
// its new A-family command were a fresh P1 request.
inline unsigned RewriteQueuedSelectionNames(
    std::uint16_t before, std::uint16_t after,
    std::uint8_t *ram, std::size_t ramSize,
    const std::array<std::uint16_t, 2> &selected) {
    if (!ram || ramSize < 0x10000u ||
        before > 0x3F0u || after > 0x3F0u ||
        (before & 15u) || (after & 15u)) return 0u;
    const unsigned distance = (static_cast<unsigned>(after) + 0x400u -
                               static_cast<unsigned>(before)) & 0x3F0u;
    // A queue-pointer byte update can briefly look like an enormous
    // forward jump (e.g. 03F0 -> 00F0 before the low byte reaches 0000).
    // Never reinterpret stale ring slots as fresh announcements.
    if (distance > 0x80u) return 0u;
    unsigned corrected = 0u;
    for (unsigned delta = 0u; delta < distance; delta += 16u) {
        const unsigned offset = (static_cast<unsigned>(before) + delta) & 0x3F0u;
        std::uint8_t *const entry = ram + 0x2648u + offset;
        if (!SelectionSoundEnvelope(entry, 0x10u)) continue;
        const std::uint16_t native = static_cast<std::uint16_t>(
            (static_cast<unsigned>(entry[2]) << 8u) | entry[3]);
        const std::uint16_t replacement = RewriteSelectionNameRingWrite(
            0xFF264Au + offset, native, 2u, ram, ramSize, selected);
        if (replacement == native) continue;
        entry[2] = static_cast<std::uint8_t>(replacement >> 8u);
        entry[3] = static_cast<std::uint8_t>(replacement);
        ++corrected;
    }
    return corrected;
}

// The ROM's actual FF2648 ring is now the only producer of name speech.
// The Z80 shared-RAM stage is reserved for the ROM's own conversion.
// Only mute separately queued character-owned 0A00 sprite speech here.
// Never block names A?/C? at the sound transport: we just corrected
// their source in the ring, and their transfer format is ROM-owned.
// The actual 618000 transport differs from the FF2648 ring:
// [0:1] is the command, [5] the prior envelope, [7] the current
// envelope. The recorded unrelated 05DB request (frame 832) starts
// a character-owned sample on voice 6. Preserve the 00xx announcer,
// confirmation, movement, music and control commands.
inline bool IsSelectionSpriteTransfer(const std::uint8_t* request) {
    if(!request||request[0]==0u||request[0]==0xffu)return false;
    return request[7]==0x0au || request[7]==0x16u;
}
inline bool AllowNativeSelectionSound(const std::uint8_t *request) {
    if (!request) return false;
    if (SelectionSoundEnvelope(request, 0x0Au))
        return false;
    return true;
}

// 87.509/87.511: preserve the board's own per-player movement ticks.
// F10 confirms P1 uses 0x84, P2 uses 0x85, each in the native form:
// 00 00 00 XX 00 00 10 00 00 00 00 00 00 00 00 00.
// If a custom grid movement occurs while the ROM is in its inter-pick
// animation, the ROM may not queue that tick itself. Append ONLY when no
// identical native request was produced during this CPU frame.
//
// Sound requests are queued as the original game queues them; playback
// occurs on the following native sound processing, not via a new ROM hook.
inline bool QueueMissingCursorMovementSound(std::uint8_t *ram, std::size_t size,
                                             std::uint16_t before,
                                             std::uint16_t after,
                                             unsigned soundCode = 0x84u) {
    if ((soundCode != 0x84u && soundCode != 0x85u) ||
        !ram || size < 0x10000u ||
        before > 0x3F0u || after > 0x3F0u ||
        (before & 15u) || (after & 15u)) return false;
    const unsigned distance = (static_cast<unsigned>(after) + 0x400u -
                               static_cast<unsigned>(before)) & 0x3F0u;
    // Never guess if the queue moved implausibly far in one native
    // frame or has wrapped so far that its contents might be overwritten.
    if (distance > 128u) return false;
    const auto nativeMoveTick = [soundCode](const std::uint8_t *p) {
        if (p[0] || p[1] || p[2] || p[3] != soundCode ||
            p[4] || p[5] || p[6] != 0x10u || p[7]) return false;
        for (unsigned n = 8; n < 16; ++n)
            if (p[n]) return false;
        return true;
    };
    for (unsigned delta = 0u; delta < distance; delta += 16u) {
        const unsigned at = (static_cast<unsigned>(before) + delta) & 0x3F0u;
        if (nativeMoveTick(ram + 0x2648u + at)) return false;
    }
    // As in the original sound ring and the existing modes::PlaySound,
    // FF2642 is the next 16-byte request slot. Preserve all prior
    // entries (including character announcements and 0x82 SFX).
    std::uint8_t *entry = ram + 0x2648u + after;
    for (unsigned i = 0; i < 16u; ++i) entry[i] = 0u;
    entry[3] = static_cast<std::uint8_t>(soundCode);
    entry[6] = 0x10u;
    const std::uint16_t next = static_cast<std::uint16_t>(
        (static_cast<unsigned>(after) + 16u) & 0x3F0u);
    ram[0x2642u] = static_cast<std::uint8_t>(next >> 8);
    ram[0x2643u] = static_cast<std::uint8_t>(next);
    return true;
}

// Phase 02 can be skipped by the custom instant second-pick handoff.
// Preserve the board's confirmation SFX without replaying name speech.
// Native ring format is the same as the captured 82/83 and 84/85 SFX.
inline unsigned FirstPickConfirmCode(unsigned side){return 0x82u+side;}
inline bool ObservedPickConfirm(const std::uint8_t* ram,std::size_t size,
                                std::uint16_t before,std::uint16_t after,
                                unsigned side){
    if(!ram||size<0x10000u||side>1u||before>0x3f0u||after>0x3f0u||
       (before&15u)||(after&15u))return false;
    const unsigned distance=(after+0x400u-before)&0x3f0u;
    if(distance>0x80u)return false;
    for(unsigned i=0;i<distance;i+=16u){
        const auto* p=ram+0x2648u+((before+i)&0x3f0u);
        if(SelectionSoundEnvelope(p,0x10u)&&p[2]==0&&p[3]==FirstPickConfirmCode(side))return true;
    }
    return false;
}
inline bool AppendSelectionRingSound(std::uint8_t* ram,std::size_t size,unsigned code){
    if(!ram||size<0x10000u||code>0xffu)return false;
    const unsigned at=(unsigned(ram[0x2642u])<<8)|ram[0x2643u];
    if(at>0x3f0u||(at&15u))return false;
    const unsigned next=(at+16u)&0x3f0u;
    auto* p=ram+0x2648u+at;
    for(unsigned i=0;i<16u;++i)p[i]=0;
    p[3]=static_cast<std::uint8_t>(code);p[6]=0x10u;
    ram[0x2642u]=static_cast<std::uint8_t>(next>>8);
    ram[0x2643u]=static_cast<std::uint8_t>(next);
    return true;
}

inline bool AppendFirstPickConfirm(std::uint8_t* ram,std::size_t size,unsigned side){
    return side<2u&&AppendSelectionRingSound(ram,size,FirstPickConfirmCode(side));
}
inline unsigned SelectionNameSource(unsigned code){
    return code>=0xa0u&&code<=0xb3u?0u:code>=0xc0u&&code<=0xd3u?1u:2u;
}
struct SelectionAudioEvidence {
    bool name[2]{},confirm[2]{};
    void Observe(const std::uint8_t* ram,std::size_t size,uint16_t before,uint16_t after){
        if(!ram||size<0x10000u||before>0x3f0u||after>0x3f0u||(before&15u)||(after&15u))return;
        const unsigned distance=(after+0x400u-before)&0x3f0u;
        if(distance>0x80u)return;
        for(unsigned i=0;i<distance;i+=16u){
            const auto* p=ram+0x2648u+((before+i)&0x3f0u);
            if(!SelectionSoundEnvelope(p,0x10u)||p[2])continue;
            const unsigned side=SelectionNameSource(p[3]);
            if(side<2u)name[side]=true;
            if(p[3]==0x82u||p[3]==0x83u)confirm[p[3]-0x82u]=true;
        }
    }
};
// Europe 961004 replay: both teams complete at frame 758, but the
// first VS wipe is frame 852. FF5104 stays 0004 through the VS screen.
// Native transition control FF5140=03 / FF5149=02 is armed at 850;
// the shadow scroll pair FF53C6/FF53C8 reaches the actual CPS-A
// registers 9/10 at 852. Use that published raster edge, not a timer,
// the pick count, or the sound queue. Stage/character IDs are irrelevant.
// Native Arcade replay frame 463 -> 464: FF5140 00 -> 01,
// FF5149 00 -> 02, FF5113 00 -> 06, CPU picks 0012/0014 -> 0016/0006.
// Announcement is the cancellation cutoff; the later VS raster still
// owns the actual screen handoff. Ignore stale data while picks remain.
// Later Arcade matches reuse step 04 with both chooser records cleared.
// Replay 10652: transition 02/06, phases/counts all zero, fight 12.
inline constexpr bool MatchupWithoutChooser(unsigned phase1,unsigned phase2,unsigned transition,unsigned fight){
    return phase1==0u&&phase2==0u&&(transition>=1u&&transition<=3u||fight==0x12u);
}
// Arcade challenger replay 5869..6087: the returning player's
// chooser is cleared, but the joined bit and native team are retained.
// Challenger replay 1346..1716 retains fight=08h instead of 12h.
// A fresh Training dummy (intro status) is not a retained Arcade team.
inline constexpr bool RetainedTeam(unsigned joined,unsigned side,unsigned phase,
    unsigned otherPhase,unsigned fight){
    return (joined&3u)==3u&&side<2u&&phase==0u&&otherPhase>=1u&&otherPhase<=7u&&(fight==8u||fight==0x12u);
}
inline constexpr bool SelectionPicksPending(unsigned joined,unsigned count1,unsigned count2,
    unsigned phase1,unsigned phase2,unsigned transition,unsigned fight){
    return !MatchupWithoutChooser(phase1,phase2,transition,fight)&&
           (((joined&1u)&&count1<2u&&!RetainedTeam(joined,0u,phase1,phase2,fight))||
            ((joined&2u)&&count2<2u&&!RetainedTeam(joined,1u,phase2,phase1,fight)));
}
// Two-human and Training paths can skip native announcement 01/02
// entirely. Their completed-character tail is the intermediate screen.
// Preserve the native 01 edge for ordinary one-player Arcade.
inline constexpr bool TwoTeamAnnouncement(unsigned joined,bool picksPending,
    unsigned phase1,unsigned phase2,unsigned count1,unsigned count2,unsigned fight){
    if((joined&3u)!=3u||picksPending)return false;
    const bool ready1=(count1==2u&&phase1>=4u&&phase1<=7u)||
        RetainedTeam(joined,0u,phase1,phase2,fight);
    const bool ready2=(count2==2u&&phase2>=4u&&phase2<=7u)||
        RetainedTeam(joined,1u,phase2,phase1,fight);
    return ready1&&ready2;
}
// Coverage of the grid only. The portrait and native fighter layers stay solid.
inline constexpr unsigned GridDissolveCoverage(bool hadGrid,unsigned elapsed){
    return !hadGrid||elapsed>=24u?0u:64u-(elapsed+1u)*64u/24u;
}
// Independent screen-space ordered reveal, one 24-frame clock per team.
inline constexpr unsigned FighterRevealCoverage(unsigned elapsed){
    return elapsed>=24u?64u:(elapsed+1u)*64u/24u;
}
inline constexpr bool SelectionAnnouncement(bool picksPending,unsigned transition){
    return !picksPending&&transition>=1u&&transition<=3u;
}
// Replay 464..558: priority 7, separate fighter palette banks:
// P1 point/reserve 0C/0D, P2 point/reserve 0F/10. No UI/background banks.
inline constexpr bool SelectionFighterObject(unsigned priority,unsigned palette){
    return priority==7u&&(palette==12u||palette==13u||palette==15u||palette==16u);
}
inline constexpr bool VersusRasterPublished(unsigned transition,unsigned substep,
    unsigned scrollY,unsigned scrollX,unsigned shadowY,unsigned shadowX){
    return transition==3u && substep>=2u &&
           scrollY!=0u && scrollX!=0u &&
           shadowY!=0u && scrollX==shadowX; // Y advances in RAM one raster ahead
}
struct SelectionPresentation {
    bool released=false;
    bool ShowCharacterGrid(unsigned step,bool playing,bool picksPending,
        unsigned transition,unsigned substep,unsigned scrollY,unsigned scrollX,
        unsigned shadowY,unsigned shadowX){
        if(!playing||step!=4u){released=false;return false;}
        // A fresh chooser (or undo before the VS transition) owns its grid.
        if(picksPending){released=false;return true;}
        if(VersusRasterPublished(transition,substep,scrollY,scrollX,shadowY,shadowX))
            released=true;
        // Latch through the entire native VS, even after its scroll changes.
        return !released;
    }
};

} // namespace port::xmvsf_select
