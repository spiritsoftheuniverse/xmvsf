// SPDX-License-Identifier: GPL-3.0-only
// Copyright (C) 2026 Tommy McLeroy
//
// X-Men vs. Street Fighter: the hidden character, Akuma, chosen with no code (the Game page's "Hidden characters"):
// Start held as a player chooses Ryu gives Akuma. The choice is the game's own (a button pressed on the cursor's
// character takes it, 00B1E8 on: the game itself gives Alpha Chun-Li for Chun-Li chosen with Start held, 00B1DA), with
// the character changed as the game takes it.
#include "xmvsf.h"
#include "session.h"
#include "alternative.h"
#include "../../../port/xmvsf_replay.h"
#include "../../../port/xmvsf_m68k_capture.h" // native accept-hook event, not inferred selection
#include "../../../port/xmvsf_character_select_layout.h" // fixed 18-slot visual/ROM map
#include "../../../port/xmvsf_selection_palette.h"
#include "../../../port/xmvsf_character_select_rewrite.h" // in-frame native bus selection writes
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace cps2recomp {

namespace {
    using namespace xmvsf;

    constexpr uint16_t kRyu = 0x12, kAkuma = 0x1E;
    constexpr uint32_t kCursor = 0x0C; // word of the choosing record: the character under the player's cursor
    bool g_start[2] = {false, false};  // each player's Start held this frame
    port::xmvsf_select::Navigation g_layout;
    bool g_layoutRunning = false;
    bool g_cancelGridOpen = false, g_cancelHandoff = false;
    bool g_trainingCancelHeld = false;
    uint8_t g_accepted[2] = {0, 0}; // real FF5183 / FF51A3 native accepted counts
    uint16_t g_committed[2][2] = {{0xFFFFu, 0xFFFFu}, {0xFFFFu, 0xFFFFu}};
    bool g_commitPending = false; // one native match handoff, not every arcade round
    unsigned g_paletteHeld[2]{};
    uint16_t g_paletteTeam[2][2]={{0xffffu,0xffffu},{0xffffu,0xffffu}};
    unsigned g_palettePick[2][2]{};
    // Match costumes are owned by the joined player, not by a chooser
    // instance. A challenger can enter while BOTH chooser phases are zero.
    bool g_paletteChooserOpened[2]{};
    void ClearMatchPalette(unsigned side){
        g_paletteTeam[side][0]=g_paletteTeam[side][1]=0xffffu;
        g_palettePick[side][0]=g_palettePick[side][1]=0u;
    }
    // The accepted character and slot form one immutable selection.
    unsigned g_committedPalette[2][2]{};
    bool g_ryuNativeVsLogged[2][2]{};
    void RememberAcceptedTeam(unsigned side){
        if(RunningAhead()||!(Ram8(kPlayersIn)&(1u<<side))||
           g_committed[side][0]==0xffffu||g_committed[side][1]==0xffffu)return;
        for(unsigned pick=0;pick<2u;++pick){
            g_paletteTeam[side][pick]=g_committed[side][pick];
            g_palettePick[side][pick]=g_committedPalette[side][pick];
        }
    }
    void CapturePickPalette(unsigned side,unsigned pick){
        g_committedPalette[side][pick]=port::xmvsf_select_palette::Current().Selected(side,g_committed[side][pick]);
        // Second accepted pick may publish a match in the same CPU frame.
        if(pick==1u)RememberAcceptedTeam(side);
    }

    // 87.519: NO extra per-player/pick voice queue and NO direct QSound
    // injection. The game's own FF2648 sound queue is rewritten at the
    // byte/word bus write. Voice code comes from kSlots[...].nameVoice.
    uint8_t g_soundAccepted[2] = {0, 0};
    bool g_firstConfirmHeard[2]={false,false};
    bool g_firstNameQueued[2]={false,false};
    port::xmvsf_select::SelectionAudioEvidence g_frameAudio;
    uint64_t g_audioFrame=0;
    unsigned g_soundTailFrames = 0u;
    // 87.509: beginning-of-frame native ring pointer and custom grid.
    // Used only to fill missing ROM 0x84 ticks on *actual* grid movement.
    uint16_t g_cursorSoundBegin = 0xFFFFu;
    uint16_t g_nameQueueHead = 0xFFFFu; // next uncorrected FF2648 request
    int g_gridBeforeFrame[2] = {-1, -1};
    // A (gamepad South / default kick 1) is the ONLY native select
    // authorization. B (East / kick 2) undoes the last accepted pick.
    // Both are edge-triggered, and the other fighting buttons remain free.
    bool g_aHeld[2] = {false, false};
    bool g_bHeld[2] = {false, false};
    bool g_confirmQueued[2] = {false, false}; // valid for THIS frame only
    // A distinct second-pick press during native phase 02 is remembered
    // for that exact cursor ID, not carried over from the first pick.
    uint16_t g_earlySecond[2] = {0xFFFFu,0xFFFFu};

    uint16_t IntendedNativeId(unsigned n) {
        const uint16_t raw =
            port::xmvsf_select::kSlots[static_cast<unsigned>(g_layout.index[n])].rom;
        // The original board's Start variations are applied at acceptance.
        // Preserve them even when the native pick write is remapped.
        if (g_start[n]) {
            if (raw == kRyu && FeatureOn("hidden_characters")) return kAkuma;
            if (raw == 0x16u) return 0x24u; // Chun-Li -> Alpha Chun-Li
        }
        return raw;
    }

    void CancelTeamPick(unsigned n) {
        if (n >= 2u) return;
        g_earlySecond[n] = 0xFFFFu;
        const uint32_t record = kChoosing + static_cast<uint32_t>(n) * kChoosingSize;
        const unsigned count = Ram8(record + 3u);
        const unsigned phase = Ram8(record);
        if (!port::xmvsf_select::CancelPickAllowed(g_cancelGridOpen,phase,count)) {
            if(count==0u)g_confirmQueued[n]=false;
            return;
        }
        const unsigned undone = count - 1u;
        if(undone==0u){g_firstConfirmHeard[n]=false;g_firstNameQueued[n]=false;}
        const std::uint16_t old = g_committed[n][undone];
        const int at = port::xmvsf_select::Find(old);
        if (at >= 0) g_layout.index[n] = at;
        g_committed[n][undone] = 0xFFFFu;
        g_committedPalette[n][undone]=0;
        g_ryuNativeVsLogged[n][undone]=false;
        g_accepted[n] = static_cast<uint8_t>(undone);
        g_soundAccepted[n] = static_cast<uint8_t>(undone);
        g_confirmQueued[n] = false;
        // A cancelled team can no longer be committed at match setup.
        g_commitPending = false;
        g_paletteTeam[n][undone]=0xffffu;
        g_palettePick[n][undone]=0;
        // Before the VS raster publishes, the native transition can
        // already be armed. Return its known selection control bytes to
        // the chooser state; never rewind a published VS or combat.
        SetRam8(0xFF5140u,0u);
        SetRam8(0xFF5149u,0u);
        // F10 native trace: phase 01 uses progress 00; phase 03 uses
        // progress 04. Reset ALL THREE fields when undoing a pick:
        // changing phase/count alone left the native animation stuck at
        // progress 02 or 06, where later A presses can be ignored.
        SetRam8(record, static_cast<uint8_t>(undone ? 3u : 1u));
        SetRam8(record + 3u, static_cast<uint8_t>(undone));
        SetRam8(record + 5u, static_cast<uint8_t>(undone ? 4u : 0u));
        SetRam16(kPicks + static_cast<uint32_t>(n * 4u + undone * 2u), 0u);
        SetRam16(record + kCursor,
                 port::xmvsf_select::kSlots[static_cast<unsigned>(g_layout.index[n])].rom);
        if (!RunningAhead())
            std::fprintf(stderr, "XMVSF 87.521 B_CANCEL P%u PICK%u\\n",
                         n + 1u, count);
    }

    bool SelectTrace(){return !RunningAhead()&&(xmvsf_replay::Current().Active()||std::getenv("XMVSF_SELECT_TRACE"));}
    void TraceSound(Machine& m,const char* kind,const uint8_t* bytes,unsigned offset,bool allowed){
        if(!SelectTrace()||!bytes)return;
        if(std::strcmp(kind,"QSOUND_TRANSFER")!=0)
            xmvsf_replay::Current().Audio(g_audioFrame,kind,bytes,offset,allowed);
        std::fprintf(stderr,"XMVSF SELECT_TRACE %s frame=%llu cycles=%llu offset=%04X allowed=%u phase=%02X/%02X count=%u/%u progress=%02X/%02X picks=%04X/%04X/%04X/%04X bytes=",
            kind,static_cast<unsigned long long>(m.frame),static_cast<unsigned long long>(m.cpu.cycles),offset,unsigned(allowed),
            Ram8(kChoosing),Ram8(kChoosing+kChoosingSize),Ram8(kChoosing+3),Ram8(kChoosing+kChoosingSize+3),
            Ram8(kChoosing+5),Ram8(kChoosing+kChoosingSize+5),
            Ram16(kPicks),Ram16(kPicks+2),Ram16(kPicks+4),Ram16(kPicks+6));
        for(unsigned i=0;i<16;++i)std::fprintf(stderr,"%02X",unsigned(bytes[i]));
        std::fputc('\n',stderr);
    }
    bool AuthoritativeSelectionSound(Machine &m, uint8_t *request) {
        const bool allowed=port::xmvsf_select::AllowNativeSelectionSound(request) &&
            !(g_layoutRunning && Ram16(kGameStep)==kGameChoosing &&
              port::xmvsf_select::IsSelectionSpriteTransfer(request));
        TraceSound(m,"QSOUND_TRANSFER",request,0,allowed);
        return allowed;
    }


    // Complete native requests, not transient native cursor positions, own
    // voice delivery. Preserve source A/B (P1) vs C/D (P2) until each
    // entry has been rewritten exactly once.
    void CorrectNativeQueue(Machine &machine, uint16_t after) {
        if (!g_layoutRunning || g_nameQueueHead == 0xFFFFu ||
            g_nameQueueHead > 0x3F0u || after > 0x3F0u ||
            (g_nameQueueHead & 15u) || (after & 15u)) return;
        const unsigned distance =
            (static_cast<unsigned>(after) + 0x400u -
             static_cast<unsigned>(g_nameQueueHead)) & 0x3F0u;
        if (distance > 0x80u) return; // pointer byte still being written
        const std::array<uint16_t, 2> selected{{
            IntendedNativeId(0u), IntendedNativeId(1u)
        }};
        // Observe original side-coded requests BEFORE canonical name rewrite.
        if(SelectTrace())for(unsigned i=0;i<distance;i+=16u){
            const unsigned at=(g_nameQueueHead+i)&0x3f0u;
            TraceSound(machine,"RING_NATIVE",machine.ram.data()+0x2648u+at,at,true);
        }
        g_frameAudio.Observe(machine.ram.data(),machine.ram.size(),g_nameQueueHead,after);
        const unsigned changed = port::xmvsf_select::RewriteQueuedSelectionNames(
            g_nameQueueHead, after, machine.ram.data(),
            machine.ram.size(), selected);
        if(SelectTrace())for(unsigned i=0;i<distance;i+=16u){
            const unsigned at=(g_nameQueueHead+i)&0x3f0u;
            TraceSound(machine,"RING_CORRECTED",machine.ram.data()+0x2648u+at,at,true);
        }
        if (changed && !RunningAhead())
            std::fprintf(stderr,
                "XMVSF 87.520 ANNOUNCER_QUEUE corrected=%u "
                "P1=%04X P2=%04X frame=%llu\n",
                changed, selected[0], selected[1],
                static_cast<unsigned long long>(machine.frame));
        g_nameQueueHead = after;
    }

    void RewriteNativeQueuedNames(Machine &machine) {
        // Scanline fallback if the guest copied a full entry directly.
        CorrectNativeQueue(machine, Ram16(kSoundQueueEnd));
    }

    bool SelectionCountdownHeld(){
        return port::xmvsf_select::HoldNativeSelectionCountdown(
            Ram8(0xFF5140u),g_layoutRunning&&Ram8(kPlaying)!=0u&&
            Ram16(kGameStep)==kGameChoosing);
    }

    void RemapSelectionWrite(Machine &machine, uint32_t address,
                             uint16_t &value, unsigned bytes) {
        // Preserve the real native timer at the RAM write boundary.
        // Native decrement/zero tests never see an expiring counter.
        const uint32_t timerAt=address&0xFFFFFFu;
        if((timerAt==port::xmvsf_select::kNativeSelectionCountdown||
            timerAt==port::xmvsf_select::kNativeSelectionCountdown+1u)&&
           SelectionCountdownHeld()&&
           port::xmvsf_select::RewriteSelectionCountdownWrite(address,value,bytes))
            return;
        const std::array<uint16_t, 2> selected{{
            IntendedNativeId(0u), IntendedNativeId(1u)
        }};
        const std::array<uint8_t, 2> accepted{{g_accepted[0], g_accepted[1]}};
        // FF2642 is the producer's commit pointer. Correct completed
        // 16-byte names here, before the ROM transfers them to QSound.
        const uint32_t at = address & 0xFFFFFFu;
        if (at == 0xFF2642u || at == 0xFF2643u) {
            const uint16_t prior = Ram16(kSoundQueueEnd);
            const uint16_t updated =
                bytes == 2u && at == 0xFF2642u ? value :
                bytes == 1u && at == 0xFF2642u
                    ? static_cast<uint16_t>(((value & 0xFFu) << 8u) | (prior & 0xFFu)) :
                bytes == 1u && at == 0xFF2643u
                    ? static_cast<uint16_t>((prior & 0xFF00u) | (value & 0xFFu)) :
                    prior;
            CorrectNativeQueue(machine, updated);
        }
        value = port::xmvsf_select::RewriteNativeSelectionWrite(
            address, value, bytes, selected, accepted);

        // The native selection countdown is held independently above.
        // Keep this authorization guard as defense against non-A writes.
        // Only a real A press can authorize native acceptance.
        for (unsigned n = 0u; n < 2u; ++n) {
            const uint32_t record = kChoosing + n * kChoosingSize;
            if (at == record && (bytes == 1u || bytes == 2u)) {
                const unsigned next = bytes == 1u ? value & 0xFFu : value >> 8u;
                const unsigned count = Ram8(record + 3u);
                const bool mayAdvanceFirst = count > 0u || g_confirmQueued[n];
                const bool mayAdvanceSecond = count > 1u ||
                    (count == 1u && g_confirmQueued[n]);
                if ((next >= 2u && !mayAdvanceFirst) ||
                    (next >= 4u && !mayAdvanceSecond)) {
                    const uint16_t prior = Ram8(record);
                    value = bytes == 1u
                        ? prior
                        : static_cast<uint16_t>((prior << 8u) | (value & 0xFFu));
                }
            }
        }

        // FF5183 / FF51A3 are the ROM's actual accepted-character
        // counters. Capture the ID AT THE RAM WRITE: the ROM can leave
        // character selection on the same frame as pick two, meaning a
        // post-frame check may otherwise never see the second accept.
        for (unsigned n = 0; n < 2u; ++n) {
            const uint32_t counter = 0xFF5183u + n * 0x20u;
            const bool wroteCounter = (bytes == 1u && at == counter) ||
                                      (bytes == 2u && at == counter - 1u);
            if (!wroteCounter) continue;
            uint8_t count = static_cast<uint8_t>(value & 0xFFu);
            // Reject native timeout and all non-A character confirms.
            // A grant stays armed until the ROM truly advances FF5183.
            if (!port::xmvsf_select::NativePickAllowed(
                    count, g_accepted[n], g_soundAccepted[n],
                    g_confirmQueued[n])) {
                count = g_accepted[n];
                value = bytes == 2u
                    ? static_cast<uint16_t>((value & 0xFF00u) | count)
                    : count;
            }
            if (count > g_accepted[n] && count <= 2u) {
                g_confirmQueued[n] = false;
            }
            // The native accepted counter is the only authority for
            // an audible selection. Not raw button presses, cursor
            // animation frames, or a guessed announcer source ID.
            // Sound grants must be issued in the committed timeline,
            // not during speculative run-ahead frames (unlike RAM, the
            // source-only ticket counters are not save-state serialized).
            if (!RunningAhead() && count > g_soundAccepted[n] && count <= 2u) {
                g_soundAccepted[n] = count;
                const unsigned pick = count - 1u;
                const std::uint16_t selected = IntendedNativeId(n);
                g_committed[n][pick] = selected;
                CapturePickPalette(n,pick);
                std::fprintf(stderr,
                    "XMVSF 87.519 ACCEPT P%u PICK%u rom=%04X name=%02X frame=%llu\n",
                    n + 1u, count, static_cast<unsigned>(selected),
                    static_cast<unsigned>(
                        port::xmvsf_select::NativeCharacterVoice(selected)),
                    static_cast<unsigned long long>(machine.frame));
            }
            if (count > g_accepted[n] && count <= 2u) {
                const unsigned pick = count - 1u;
                if(g_committed[n][pick]==0xFFFFu){
                    g_committed[n][pick] = IntendedNativeId(n);
                    CapturePickPalette(n,pick);
                }
                if (count == 2u) g_commitPending = true;
                std::fprintf(stderr,
                    "XMVSF 87.500 BUS_ACCEPT P%u PICK%u: id=%04X count=%u\n",
                    n + 1u, pick + 1u, g_committed[n][pick], count);
            }
        }
    }

    // 00B1E8: a player's choosing record (A4) takes the character under its cursor
    bool Chosen(M68K &c) {
        const uint32_t record = c.a[4] & 0xFFFFFF;
        if (record != kChoosing && record != kChoosing + kChoosingSize) {
            return false;
        }
        const int n = record == kChoosing ? 0 : 1;
        // Real M68K hook entry, before any P1/P2 selection changes.
        // The custom cursor's ID must be in the ORIGINAL record before
        // the ROM's subsequent accept logic executes. Unlike a cosmetic
        // post-frame rewrite, the bus filter also covers its pick writes.
        if (g_layoutRunning && Ram8(record + 3u) < 2u) {
            const unsigned slot = static_cast<unsigned>(g_layout.index[n]);
            SetRam16(record + kCursor, port::xmvsf_select::kSlots[slot].rom);
        }
        // This does not assert that a character was actually committed.
        xmvsf_f10::Capture::Get().AcceptHook(
            c, n, record, Ram8(record), Ram16(record + kCursor));
        if (FeatureOn("hidden_characters") && g_start[n] && Ram16(record + kCursor) == kRyu) {
            SetRam16(record + kCursor, kAkuma);
        }
        // F10 proved this hook does not fire for P1's second team pick.
        // It is logged; Training's handoff comes from native phase 03->04.
        session::CharacterAccepted(n);
        return false;
    }
} // namespace

// Run BEFORE Training input ownership routing. A single physical B
// edge remains a single cancellation even when it changes owner.
void ChoosingCancelBeforeRouting(Machine& machine){
    const bool choosing=machine.video.hudShock&&Ram8(kPlaying)!=0u&&
                        Ram16(kGameStep)==kGameChoosing;
    if(!choosing||!g_layoutRunning){
        g_cancelGridOpen=choosing;
        g_cancelHandoff=false;
        g_trainingCancelHeld=(machine.players[0]&kKick2)!=0u;
        return;
    }
    const unsigned joined=Ram8(kPlayersIn);
    const unsigned p1=Ram8(kChoosing+3u),p2=Ram8(kChoosing+kChoosingSize+3u);
    const bool pending=port::xmvsf_select::SelectionPicksPending(joined,p1,p2,
        Ram8(kChoosing),Ram8(kChoosing+kChoosingSize),Ram8(0xFF5140u),Ram8(kFight));
    // The opponent/stage announcement starts before the actual VS wipe.
    if(port::xmvsf_select::SelectionAnnouncement(pending,Ram8(0xFF5140u))||
        port::xmvsf_select::TwoTeamAnnouncement(joined,pending,Ram8(kChoosing),
            Ram8(kChoosing+kChoosingSize),p1,p2,Ram8(kFight)))
        g_cancelHandoff=true;
    g_cancelGridOpen=!g_cancelHandoff;
    const bool held=(machine.players[0]&kKick2)!=0u;
    const bool edge=held&&!g_trainingCancelHeld;
    g_trainingCancelHeld=held;
    if(!session::InSession()||!g_cancelGridOpen||!held)return;
    // Suppress physical A/X/Y and B while cancelling/holding B.
    // Ownership is routed only after the chosen record is restored.
    machine.players[0]&=static_cast<uint16_t>(
        ~(kPunch1|kPunch2|kPunch3|kKick1|kKick2|kKick3));
    if(!edge)return;
    const int target=port::xmvsf_select::TrainingCancelSide(p1,p2);
    if(target<0){
        g_confirmQueued[0]=false;
        g_earlySecond[0]=0xffffu;
        return;
    }
    const uint32_t record=kChoosing+unsigned(target)*kChoosingSize;
    if(!port::xmvsf_select::CancelPickAllowed(true,Ram8(record),Ram8(record+3u)))return;
    machine.players[0]&=static_cast<uint16_t>(~(kRight|kLeft|kUp|kDown));
    CancelTeamPick(unsigned(target));
    if(target==0&&p1==2u){
        // Dummy has no accepted picks. Reset any pending input/preview
        // state and hand the controller back to the reopened P1 slot.
        g_confirmQueued[1]=false;g_earlySecond[1]=0xffffu;
        g_aHeld[1]=g_bHeld[1]=false;g_paletteHeld[1]=0;
        g_layout.Advance(1,0u,false);
        session::RewindTrainingSelection();
        machine.video.hideP2Selector=true;
    }
}

void ChoosingBeforeFrame(Machine &machine) {
    // 87.479: draw the ROM's original selector frames and flicker.
    // A palette-27 blanket OAM filter hid real P1/P2 cursor pixels.
    machine.video.hideP2Selector = false;
    for (int n = 0; n < 2; n++) {
        g_start[n] = (machine.players[n] & kStart) != 0;
    }
}

// The game keeps its own accept/animation/sound/mode routines. Only input
// navigation and the cursor's source word are replaced; buttons still go
// through the unmodified native accept routine. Called AFTER Training P1->P2
// ownership routing so the active dummy receives the same new grid.
void ChoosingLayoutBeforeCpu(Machine &machine) {
    g_audioFrame=machine.frame+1;
    // Departed players must never color an Arcade CPU that replaces them.
    // Clear on session exit or loss of ownership, not on a new grid.
    const unsigned joined=Ram8(kPlayersIn);
    for(unsigned side=0;side<2u;++side){
        if(!machine.video.hudShock||!Ram8(kPlaying)||!(joined&(1u<<side))){
            ClearMatchPalette(side);
            g_paletteChooserOpened[side]=false;
        }
    }
    // Only the native XMVSF custom frontend owns this layout. Do not change
    // arcade-replay/headless/online default ROM selection when it is off.
    const bool choosing = machine.video.hudShock &&
                          Ram8(kPlaying) != 0 &&
                          Ram16(kGameStep) == kGameChoosing &&
                          !port::xmvsf_select::MatchupWithoutChooser(
                              Ram8(kChoosing),Ram8(kChoosing+kChoosingSize),Ram8(0xFF5140u),Ram8(kFight));
    if (!choosing) {
        machine.selectionRamWriteOverride = nullptr;
        // The second accepted pick can leave choosing in the SAME frame.
        // Keep filtering native sound requests for a bounded drain tail
        // so a delayed B3/C-family name cannot leak into the VS handoff.
        if (g_layoutRunning) g_soundTailFrames = 30u;
        machine.selectionSoundRequestFilter = g_soundTailFrames > 0u
            ? &AuthoritativeSelectionSound : nullptr;
        machine.selectionVoiceQueueBeforeSound = nullptr;
        g_nameQueueHead = 0xFFFFu;
        if (g_soundTailFrames > 0u) {
            --g_soundTailFrames;
        } else {
            g_soundAccepted[0] = g_soundAccepted[1] = 0u;
        }
        g_cursorSoundBegin = 0xFFFFu;
        g_gridBeforeFrame[0] = g_gridBeforeFrame[1] = -1;
        if (g_layoutRunning) g_layout.Reset();
        for (unsigned n = 0u; n < 2u; ++n) {
            g_aHeld[n] = g_bHeld[n] = g_confirmQueued[n] = false;
            g_earlySecond[n] = 0xFFFFu;
        }
        g_layoutRunning = false;
        g_paletteChooserOpened[0]=g_paletteChooserOpened[1]=false;
        g_cancelGridOpen=false;g_cancelHandoff=false;
        g_accepted[0] = g_accepted[1] = 0;
        return;
    }
    if (!g_layoutRunning) {
        g_layout.Reset();
        g_committed[0][0] = g_committed[0][1] = 0xFFFFu;
        g_committed[1][0] = g_committed[1][1] = 0xFFFFu;
        for(auto& slots:g_committedPalette)slots[0]=slots[1]=0;
        for(auto& slots:g_ryuNativeVsLogged)slots[0]=slots[1]=false;
        g_commitPending = false;
        g_soundAccepted[0] = g_soundAccepted[1] = 0u;
        g_firstConfirmHeard[0]=g_firstConfirmHeard[1]=false;
        g_firstNameQueued[0]=g_firstNameQueued[1]=false;
        for (unsigned n = 0u; n < 2u; ++n) {
            g_aHeld[n] = g_bHeld[n] = g_confirmQueued[n] = false;
            g_earlySecond[n] = 0xFFFFu;
            g_paletteHeld[n]=0;
            // Do not discard either team's accepted palette here.
            // The first actual chooser activation below invalidates only
            // the newly selecting side; a zero-phase incumbent survives.
            g_paletteChooserOpened[n]=false;
        }
        g_layoutRunning = true;
        g_cancelGridOpen=true;g_cancelHandoff=false;
    }
    g_soundTailFrames = 0u; // fresh selection owns its own audio
    // Keep this active for the ROM's actual writes during RunFrame.
    // F10's separate RAM write observer remains undisturbed.
    machine.selectionRamWriteOverride = &RemapSelectionWrite;
    // The native sound ROM owns queue delivery and correct QSound format.
    // We alter ONLY its announcer byte at FF2648 when the ROM writes it.
    machine.selectionVoiceQueueBeforeSound = &RewriteNativeQueuedNames;
    machine.selectionSoundRequestFilter = &AuthoritativeSelectionSound;
    g_cursorSoundBegin = Ram16(kSoundQueueEnd);
    // Reset each frame so speculative run-ahead cannot desynchronize us.
    g_nameQueueHead = g_cursorSoundBegin;
    g_frameAudio={};
    g_gridBeforeFrame[0] = g_layout.index[0];
    g_gridBeforeFrame[1] = g_layout.index[1];

    for (int n = 0; n < 2; ++n) {
        const uint32_t record = kChoosing + static_cast<uint32_t>(n) * kChoosingSize;
        // The native 03->04 transition means the second character was
        // accepted. Steps 04..06 are the game's MODE/SPEED choices and
        // MUST retain real directional input (87.477 regression lesson).
        unsigned phase = Ram8(record);
        const unsigned count = Ram8(record + 3u);
        if((joined&(1u<<n))&&phase>=1u&&phase<=3u&&!g_paletteChooserOpened[n]){
            g_paletteChooserOpened[n]=true;
            ClearMatchPalette(unsigned(n));
        }
        // The previous CPU frame has committed the first pick and the
        // custom layout has already advanced to the second cell. Its
        // original phase-02 animation timer must not own input readiness.
        // Phase 03 / progress 04 is the native ready pair, already used
        // by B-cancel and the confirmed-count recovery path.
        // Only promote a truly committed first pick, never a timeout
        // or a transient native count. Leave phase 04+ and P2 ownership
        // routing to the ROM/session respectively.
        if(phase==2u&&count==1u&&g_accepted[n]==1u&&
           g_soundAccepted[n]==1u&&g_committed[n][0]!=0xFFFFu){
            // Phase 02 owns TWO distinct native requests: the announcer
            // and the confirmation effect. Skipping it must preserve both.
            // A canonical name appended here is already rewritten: move the
            // queue observation head past it so P2 cannot become P1 speech.
            if(!RunningAhead()){
                const unsigned code=port::xmvsf_select::NativeCharacterVoice(g_committed[n][0]);
                const bool hadName=g_firstNameQueued[n],hadConfirm=g_firstConfirmHeard[n];
                const unsigned injectedBegin=Ram16(kSoundQueueEnd);
                if(!hadName&&code!=0xffffu)
                    g_firstNameQueued[n]=port::xmvsf_select::AppendSelectionRingSound(machine.ram.data(),machine.ram.size(),code);
                if(!hadConfirm)
                    g_firstConfirmHeard[n]=port::xmvsf_select::AppendFirstPickConfirm(machine.ram.data(),machine.ram.size(),n);
                g_nameQueueHead=Ram16(kSoundQueueEnd);
                if(SelectTrace()&&injectedBegin<=0x3f0u&&g_nameQueueHead<=0x3f0u){
                    const unsigned distance=(g_nameQueueHead+0x400u-injectedBegin)&0x3f0u;
                    if(distance<=32u)for(unsigned i=0;i<distance;i+=16u){
                        const unsigned at=(injectedBegin+i)&0x3f0u;
                        TraceSound(machine,"RING_RESTORED",machine.ram.data()+0x2648u+at,at,true);
                    }
                }
                std::fprintf(stderr,"XMVSF SELECT FIRST_AUDIO P%d id=%04X name=%02X native_name=%u native_confirm=%u queued_name=%u queued_confirm=%u frame=%llu\n",
                    n+1,g_committed[n][0],code,unsigned(hadName),unsigned(hadConfirm),unsigned(g_firstNameQueued[n]),unsigned(g_firstConfirmHeard[n]),static_cast<unsigned long long>(machine.frame));
            }
            SetRam8(record+5u,4u);
            SetRam8(record,3u);
            phase=3u;
            if(!RunningAhead())
                std::fprintf(stderr,"XMVSF SELECT INSTANT_SECOND_READY P%d frame=%llu\n",
                    n+1,static_cast<unsigned long long>(machine.frame));
        }
        // The unjoined side belongs to native Start/join, not the grid.
        // Do not consume its inputs or allow a phase-zero preview to move.
        if (!(Ram8(kPlayersIn) & (1u << n)) || phase == 0u) {
            g_aHeld[n] = g_bHeld[n] = g_confirmQueued[n] = false;
            g_earlySecond[n] = 0xFFFFu;
            g_layout.Advance(n,0u,false);
            g_paletteHeld[n]=0;
            continue;
        }
        const uint16_t physical = machine.players[n];
        const bool a = (physical & kKick1) != 0u;
        const bool b = (physical & kKick2) != 0u;
        const bool aEdge = a && !g_aHeld[n];
        const bool bEdge = b && !g_bHeld[n];
        g_aHeld[n] = a;
        g_bHeld[n] = b;
        // F10's native phases/accept counts advance together:
        // 01/0 -> 02/1 -> 03/1 -> 04/2. After a rollback (or a
        // rejected native timeout), a phase ahead of its count is
        // inconsistent. Recover only on a fresh A press, never during
        // the ROM's legitimate selection animation.
        if (aEdge && !b && ((count == 0u && phase == 2u) ||
                            (count == 1u && phase == 4u))) {
            const unsigned restored = count == 0u ? 1u : 3u;
            SetRam8(record, static_cast<uint8_t>(restored));
            SetRam8(record + 5u, static_cast<uint8_t>(count == 0u ? 0u : 4u));
            if (!RunningAhead())
                std::fprintf(stderr,
                    "XMVSF 87.524 A_RECOVER P%u count=%u phase=%u->%u\\n",
                    n + 1u, count, phase, restored);
        }
        // The custom character grid has no native mode/speed rows. Outside
        // Training, give each completed side the same default confirmation
        // pulses as Training's P1 tail, without transferring controller ownership.
        // Only AFTER two real accepted characters; never auto-pick a fighter.
        if (!session::InSession() && count == 2u && phase >= 4u && phase <= 6u) {
            machine.players[n] &= static_cast<uint16_t>(~(kPunch1|kPunch2|kPunch3|kKick1|kKick2|kKick3));
            if (!b && (aEdge || (machine.frame % 12u == 4u))) machine.players[n] |= kPunch1;
        }
        // Character selection is explicitly A/B, not all six attacks.
        // The custom grid is the sole character-navigation owner. The
        // native grid must NOT also process direction against remapped IDs.
        // Actual grid moves still queue the original 84/85 sound below.
        if (count < 2u || b) {
            machine.players[n] &= static_cast<uint16_t>(
                ~(kPunch1 | kPunch2 | kPunch3 |
                  kKick1 | kKick2 | kKick3));
        }
        if (bEdge && !session::InSession() && g_cancelGridOpen) {
            // Arcade and Versus: each joined player can undo their own
            // last pick until the VS raster is actually handed off.
            CancelTeamPick(static_cast<unsigned>(n));
            machine.players[n] &= static_cast<uint16_t>(
                ~(kRight|kLeft|kUp|kDown));
        }
        const bool selecting = Ram8(record) <= 3u && Ram8(record + 3u) < 2u;
        const unsigned direction = b ? 0u : physical & (kRight | kLeft | kDown | kUp);
        const int before = g_layout.index[n];
        g_layout.Advance(n, direction, selecting);
        if (selecting && Ram8(record + 3u) == 1u) {
            // The first pick is no longer a valid cursor destination.
            g_layout.index[n] = port::xmvsf_select::SkipTeamIndex(
                before, g_layout.index[n], direction, g_committed[n][0]);
        }
        if (selecting) {
            machine.players[n] &= static_cast<uint16_t>(~(kRight|kLeft|kDown|kUp));
            const unsigned slot = static_cast<unsigned>(g_layout.index[n]);
            SetRam16(record + kCursor, port::xmvsf_select::kSlots[slot].rom);
        }
        // Fallback only if an unusual native path remains in phase 02.
        // A new physical A edge in the first-pick animation is a real
        // request for the visible second character. Keep it until the
        // ROM is ready, without skipping native animation or replaying
        // the held first-pick button. Moving, B, or changing ID cancels.
        const unsigned readyPhase=Ram8(record), readyCount=Ram8(record+3u);
        const auto target=IntendedNativeId(static_cast<unsigned>(n));
        // Default Xbox X=LP, Y=MP. X cycles down, Y cycles up.
        // Consume the edges after the authoritative cursor move and after
        // the Training P1->P2 routing; never cycle the unjoined side.
        const unsigned paletteKeys=physical&(kPunch1|kPunch2);
        const unsigned paletteEdge=paletteKeys&~g_paletteHeld[n];
        g_paletteHeld[n]=paletteKeys;
        if(selecting&&!RunningAhead()&&!b&&!a&&paletteEdge!=0u&&
           paletteEdge!=(kPunch1|kPunch2))
            port::xmvsf_select_palette::Current().Cycle(n,target,
                paletteEdge&kPunch1?1:-1);
        const bool duplicate=readyCount==1u &&
            port::xmvsf_select::SameTeamCharacter(g_committed[n][0],target);
        if(b||readyCount!=1u||readyPhase<2u||readyPhase>3u||
           g_earlySecond[n]!=target||before!=g_layout.index[n])
            g_earlySecond[n]=0xFFFFu;
        if(aEdge&&!b&&!duplicate&&readyCount==1u&&readyPhase==2u){
            g_earlySecond[n]=target;
            if(!RunningAhead())
                std::fprintf(stderr,"XMVSF SELECT SECOND_PRESS_LATCHED P%d id=%04X\n",n+1,target);
        }
        const bool deferred=g_earlySecond[n]!=0xFFFFu&&readyCount==1u&&readyPhase==3u;
        if (port::xmvsf_select::FreshPickPress(
                aEdge||deferred,b,readyPhase,readyCount,duplicate)) {
            g_earlySecond[n]=0xFFFFu;
            g_confirmQueued[n] = true;
            // EXACTLY one native confirm pulse, on the actual A edge.
            // Original K Ryu uses the native kick confirmation, so the
            // guest selects its own K portrait and fighter palette.
            // X/Y still only edit choices; B still cancels.
            using PaletteCatalog=port::xmvsf_select_palette::Catalog;
            const unsigned choice=port::xmvsf_select_palette::Current().Selected(n,target);
            if(PaletteCatalog::NativeRyuK(target,choice))
                machine.players[n] |= kKick1;
            else machine.players[n] |= kPunch1;
            if (!RunningAhead())
                std::fprintf(stderr,
                    "XMVSF 87.525 A_ONLY P%u count=%u phase=%u id=%04X\\n",
                    n + 1u, static_cast<unsigned>(Ram8(record + 3u)),
                    static_cast<unsigned>(Ram8(record)),
                    IntendedNativeId(static_cast<unsigned>(n)));
        }
    }
    // Seed the nonzero native reload BEFORE the first guest CPU
    // instruction, including a selection resumed with an expired timer.
    // The bus guard holds both bytes until the native chooser leaves
    // phase zero; stage announcement, VS and combat clocks stay native.
    if(SelectionCountdownHeld())
        SetRam16(port::xmvsf_select::kNativeSelectionCountdown,
                 port::xmvsf_select::kNativeSelectionCountdownHold);
    // 87.504 F10-only observation of the exact custom positions sent to
    // native selection this frame. No navigation/ROM/audio changes.
    xmvsf_f10::Capture::Get().CustomGridBeforeCpu(
        machine, g_layout.index[0], g_layout.index[1]);
}

// The ROM can write its original cursor after the beforeFrame hook. Keep the
// new horizontal mapping authoritative at the end of the native CPU frame,
// where the SDL composition reads FF518C / FF51AC. Native accept processing
// still runs untouched; commit only on the two real FF5183/FF51A3 edges.
void ChoosingLayoutAfterFrame(Machine &machine) {
    if (!g_layoutRunning || !machine.video.hudShock ||
        Ram16(kGameStep) != kGameChoosing || !Ram8(kPlaying)) return;
    bool autoAdvance[2]={false,false};
    for (int n = 0; n < 2; ++n) {
        const uint32_t record = kChoosing + static_cast<uint32_t>(n) * kChoosingSize;
        uint8_t accepted = Ram8(record + 3u);
        const uint8_t prior = g_accepted[n];
        // Even with the native countdown held, a stray native write must
        // never force a selection past our A-only control scheme, even
        // if a native write escaped the normal bus-write override.
        if (accepted > g_soundAccepted[n]) {
            if (g_confirmQueued[n] &&
                accepted == static_cast<unsigned>(g_soundAccepted[n]) + 1u) {
                // Source-native accept without the normal write callback:
                // legal only during THIS actual A-press frame.
                g_soundAccepted[n] = accepted;
                g_committed[n][accepted - 1u] = IntendedNativeId(n);
                CapturePickPalette(n,accepted-1u);
            } else {
                if (!RunningAhead())
                    std::fprintf(stderr,
                        "XMVSF 87.525 BLOCK_AUTO_PICK P%u native=%u authorized=%u\\n",
                        n + 1u, accepted, g_soundAccepted[n]);
                accepted = g_soundAccepted[n];
                SetRam8(record + 3u, accepted);
                SetRam8(record, static_cast<uint8_t>(accepted ? 3u : 1u));
                SetRam8(record + 5u, static_cast<uint8_t>(accepted ? 4u : 0u));
            }
        }
        const unsigned slot = static_cast<unsigned>(g_layout.index[n]);
        if (accepted > prior && accepted <= 2u) {
            for (unsigned pick = prior; pick < accepted; ++pick) {
                const uint32_t pickAt = kPicks + static_cast<uint32_t>(n * 4u + pick * 2u);
                const uint16_t target = port::xmvsf_select::kSlots[slot].rom;
                const uint16_t native = Ram16(pickAt);
                // Preserve the ROM's Start+Ryu/Akuma or Start+Chun-Li/Alpha
                // variation if that feature is enabled on this machine.
                const bool hidden = FeatureOn("hidden_characters") && g_start[n] &&
                    ((target == 0x12u && native == kAkuma) ||
                     (target == 0x16u && native == 0x24u));
                const uint16_t committed = hidden ? native : target;
                // Preserve the EXACT ID captured at the native accept
                // write. Do not recompute from a cursor that may have
                // already moved to the following character.
                const uint16_t fixed = g_committed[n][pick] != 0xFFFFu
                    ? g_committed[n][pick] : committed;
                const bool uncaptured=g_committed[n][pick]==0xFFFFu;
                g_committed[n][pick] = fixed;
                if(uncaptured)CapturePickPalette(n,pick);
                if (native != fixed) SetRam16(pickAt, fixed);
                std::fprintf(stderr,
                    "XMVSF 87.500 native select P%d PICK%d: native=%04X mapped=%04X count=%u\n",
                    n + 1, pick + 1, native, fixed, accepted);
            }
            // The second character defaults to the next cell across,
            // as native Cyclops->Wolverine / Ryu->Ken did.
            if (prior == 0u && accepted == 1u) {
                CorrectNativeQueue(machine,Ram16(kSoundQueueEnd));
                g_firstNameQueued[n]=g_frameAudio.name[n];
                g_firstConfirmHeard[n]=g_frameAudio.confirm[n];
                autoAdvance[n]=true;
                g_layout.index[n] = port::xmvsf_select::NextTeamIndex(g_layout.index[n]);
            }
        }
        if (accepted == 2u && g_accepted[n] < 2u) {
            g_commitPending = true;
            // Commit costumes when the second real pick is accepted,
            // before any stage hook or chooser reset can lose them.
            RememberAcceptedTeam(unsigned(n));
        }
        g_accepted[n] = accepted;
        // A grant may outlive this CPU frame ONLY if the game actually
        // accepted it. End-of-frame expiry prevents any ghost dummy pick
        // from a prior A press or controller handoff.
        g_confirmQueued[n] = false;
        // Native phase writes are already gated in RemapSelectionWrite.
        // Do not force the phase backward here: phase 02 (the first-pick
        // animation) must reach 03 before the next A can be accepted.
        // Write AFTER the ROM's original navigation, not only before it.
        // Do not overwrite native mode/speed (steps 4+) or completed picks.
        if (accepted < 2u && Ram8(record) <= 3u && Ram8(record) != 0u &&
            (Ram8(kPlayersIn) & (1u << n))) {
            const unsigned preview = static_cast<unsigned>(g_layout.index[n]);
            SetRam16(record + kCursor, port::xmvsf_select::kSlots[preview].rom);
        }
    }
    // The original ROM already plays 0x84 when it handles movement.
    // During the first->second pick animation our custom grid can move
    // while its native movement sound is temporarily gated. Compare the
    // grid and this frame's native sound ring, and fill ONLY a missing
    // movement tick. Do NOT treat the automatic next-cell hop as a
    // directional press: the replay shows it retriggering the same QSound
    // sample channels one frame after confirmation (658->659, 788->789).
    // F10 87.511: the ROM uses distinct native sound IDs:
    // P1 0x84, P2 0x85. Injecting 0x84 for P2 caused audible
    // double-ticks on top of P2's native 0x85 movement.
    const bool p1Moved = !autoAdvance[0] && g_gridBeforeFrame[0] >= 0 &&
                         g_gridBeforeFrame[0] != g_layout.index[0];
    const bool p2Moved = !autoAdvance[1] && g_gridBeforeFrame[1] >= 0 &&
                         g_gridBeforeFrame[1] != g_layout.index[1];
    if ((p1Moved || p2Moved) && g_cursorSoundBegin != 0xFFFFu &&
        !RunningAhead() && machine.ram.size() >= 0x10000u) {
        // Both sides can move on one frame; scan for the native ID
        // belonging to each side. The ring helper never doubles an ID
        // already queued by the ROM in that frame.
        for (unsigned side = 0; side < 2u; ++side) {
            if (!(side == 0u ? p1Moved : p2Moved)) continue;
            const uint16_t after = Ram16(kSoundQueueEnd);
            const unsigned soundCode = side == 0u ? 0x84u : 0x85u;
            if (port::xmvsf_select::QueueMissingCursorMovementSound(
                    machine.ram.data(), machine.ram.size(),
                    g_cursorSoundBegin, after, soundCode)) {
                std::fprintf(stderr,
                    "XMVSF 87.511 cursor tick: P%u native omitted %02X frame=%llu\n",
                    side + 1u, soundCode,
                    static_cast<unsigned long long>(machine.frame));
            }
        }
    }
}

// 87.505: Render identity from the same custom slot that is committed
// to the native team, not the ROM's transient FF518C/FF51AC cursor word.
// The F10 87.504 capture showed native cursor=0008 (Gambit) while the
// custom second slot was 0006 (Rogue), subsequently committed at FF50B2.
// Read-only: this does NOT change navigation, phase, audio or accepted picks.
// Read only the custom-confirmed identity for an accepted team slot.
// The ROM can temporarily report a different ID (or even an off-grid
// value) at FF50B0/FF50B2 during the selection animation. Never use
// that transient value to place a frozen custom cursor.
uint16_t ChoosingVisualCommittedId(unsigned side, unsigned pick) {
    if (side >= 2u || pick >= 2u || !g_layoutRunning)
        return 0xFFFFu;
    if (g_soundAccepted[side] <= pick && g_accepted[side] <= pick)
        return 0xFFFFu;
    return g_committed[side][pick];
}

uint16_t ChoosingVisualCharacterId(unsigned side) {
    if (side >= 2u) return 0xFFFFu;
    const uint32_t record = kChoosing + static_cast<uint32_t>(side) * kChoosingSize;
    if (!g_layoutRunning) return Ram16(record + kCursor);
    if (g_soundAccepted[side] >= 2u || Ram8(record + 3u) >= 2u) {
        // Completed selectors belong at the second custom pick, never
        // at a stale/incomplete native FF50B2 word.
        const uint16_t committed = g_committed[side][1];
        if (port::xmvsf_select::Find(committed) >= 0) return committed;
    }
    const unsigned slot = static_cast<unsigned>(g_layout.index[side]);
    return port::xmvsf_select::kSlots[slot].rom;
}

// The native 00BAEA stage hook is before the ROM constructs its final
// match records. Apply each accepted player team there ONE time. Never
// replace Arcade CPU opponents on later matches with stale selector data.
// Read only the actual accepted costume, not the mutable hover memory.
// Native CPU palettes are intentionally excluded, even if Training saved
// a custom costume for the same character ID on this side.
int ChoosingMatchPalette(unsigned side,unsigned pick,unsigned id){
    if(side>=2u||pick>=2u||!(Ram8(xmvsf::kPlayersIn)&(1u<<side)))return -1;
    if(g_layoutRunning&&g_soundAccepted[side]>pick&&g_committed[side][pick]==id)
        return int(g_committedPalette[side][pick]);
    if(g_paletteTeam[side][pick]==id)return int(g_palettePick[side][pick]);
    return -1;
}

void ApplyCustomTeamPicksBeforeMatch() {
    if (!g_commitPending) return;
    for (int n = 0; n < 2; ++n) {
        if (!(Ram8(kPlayersIn) & (1u<<n))) continue;
        if (g_committed[n][0] == 0xFFFFu || g_committed[n][1] == 0xFFFFu)
            continue;
        for (unsigned pick = 0; pick < 2u; ++pick) {
            SetRam16(kPicks + static_cast<uint32_t>(n * 4u + pick * 2u),
                     g_committed[n][pick]);
            g_paletteTeam[n][pick]=g_committed[n][pick];
            g_palettePick[n][pick]=g_committedPalette[n][pick];
        }
    }
    g_commitPending = false;
}

// The native palette chip copies video RAM before the first entrance
// sprites. Recolor the upload itself, not RAM or a post-Fight frame.
// This also covers palette re-uploads made during tag-out/entrance.
static void TransformSelectionPalette(native_video::PaletteUpload& upload){
    using namespace xmvsf;
    using namespace port::xmvsf_select_palette;
    const auto& catalog=Current();
    if(!catalog.loaded||!Ram8(kPlaying)||upload.source!=kPaletteBuffer||!(upload.pages&1u))return;
    const unsigned step=Ram16(kGameStep);
    auto* colors=upload.colours[0];
    if(step==kGameChoosing&&Ram8(0xff5140u)==3u&&Ram8(0xff5149u)>=2u){
        // Native VS OAM captures 900/930 show four disjoint five-bank
        // portrait groups: P1 point 4..8, reserve 9..13; P2 14..18, 19..23.
        // Their art has its own pens. Use the same projection as the editor.
        for(unsigned side=0;side<2;++side)for(unsigned pick=0;pick<2;++pick){
            const unsigned id=Ram16(kPicks+side*4u+pick*2u);
            const int slot=ChoosingMatchPalette(side,pick,id);
            if(!Catalog::ValidId(id)||slot<0)continue;
            const unsigned selected=unsigned(slot);
            // Native Ryu K was requested through the guest's kick
            // accept path. Leave all five native VS banks untouched.
            if(Catalog::NativeRyuK(id,selected)){
                if(!RunningAhead()&&!g_ryuNativeVsLogged[side][pick]){
                    g_ryuNativeVsLogged[side][pick]=true;
                    const unsigned first=4u+side*10u+pick*5u;
                    for(unsigned bank=first;bank<first+5u;++bank){
                        std::fprintf(stderr,"XMVSF RYU_NATIVE_K_VS P%u PICK%u bank=%02X",side+1u,pick+1u,bank);
                        for(unsigned pen=0;pen<16u;++pen)
                            std::fprintf(stderr," %04X",unsigned(colors[bank*16u+pen]));
                        std::fprintf(stderr,"\n");
                    }
                }
                continue;
            }
            const auto* base=catalog.Get(id,0);const auto* wanted=catalog.Get(id,selected);
            if(!selected||!base||!wanted)continue;
            const unsigned first=4+side*10+pick*5;
            for(unsigned bank=first;bank<first+5;++bank)
                ProjectVersusBank(id,colors+bank*16,*base,*wanted);
        }
        return;
    }
    // Results replay latest(5): FF5104 changes 08 -> 0C at frame
    // 10349, with both team records and their accepted costumes intact.
    // Do not abandon the palette upload filter at the score/quote boundary.
    constexpr unsigned kGameResults=0x0cu;
    if(step!=kGameMatch&&step!=kGameResults)return;
    const bool results=step==kGameResults;
    const unsigned result=Ram8(0xff5005u);
    const unsigned winner=result==1u?0u:result==2u?1u:2u;
    const bool quotePortraits=results&&Ram16(0xff5108u)>=4u;
    // The results scene moves the winner's live sprite to bank 0C.
    // In the captured quote (10448+) banks 12..16 hold the point's
    // large portrait, 17..1B hold the partner. These are not body banks.
    if(quotePortraits){
        if(winner>=2u||!(Ram8(kPlayersIn)&(1u<<winner)))return;
        for(unsigned position=0;position<2u;++position){
            const unsigned record=Player(winner)+position*kPartners;
            const unsigned id=Ram16(record+kCharacter);
            const unsigned pick=Ram8(record+0x220u)&1u;
            const int selected=ChoosingMatchPalette(winner,pick,id);
            if(selected<=0||Catalog::NativeRyuK(id,unsigned(selected)))continue;
            const auto* base=catalog.Get(id,0);
            const auto* wanted=catalog.Get(id,unsigned(selected));
            if(!base||!wanted)continue;
            const unsigned first=0x12u+position*5u;
            for(unsigned bank=first;bank<first+5u;++bank)
                ProjectVersusBank(id,colors+bank*16,*base,*wanted);
        }
    }
    // No fight-phase gate: entrances, taunts, tags and victory reuse
    // these banks. The record's palette pointer identifies the owner;
    // inactive records remain eligible for outgoing animations.
    struct Candidate {
        AnimationRowMatch match{};
        const Slot* wanted=nullptr;
        unsigned id=0xffffu,side=0,choice=0;
        bool owner=false,ambiguous=false;
    };
    for(unsigned bank=0x0c;bank<=(quotePortraits?0x0eu:0x19u);++bank){
        const bool auxiliary=bank>=0x18u;
        const unsigned group=auxiliary?0u:(bank-0x0c)/3;
        // Quote's centered winner uses bank 0C regardless of the side
        // that won. Keep native owner mapping for the tally/KO scene.
        const unsigned side=quotePortraits?winner:(group&1u);
        if(side>=2u)continue;
        const unsigned expected=auxiliary?0u:(bank-0x0c)%3u;
        // The palette bank's live native record must belong to a human.
        // No matching RGB pattern may override that ownership decision.
        const unsigned joined=Ram8(kPlayersIn)&3u;
        if(!auxiliary&&!(joined&(1u<<side)))continue;
        // Shared effect banks have no unambiguous side pointer. Leave them
        // native in CPU matches rather than risk tinting a CPU effect.
        if(auxiliary&&joined!=3u)continue;
        unsigned preferred=0xffffu,preferredPick=2u;
        if(!auxiliary){
            for(unsigned slot=0;slot<2;++slot){
                const unsigned record=Player(side)+slot*kPartners;
                if(quotePortraits?slot==0u:
                   (Ram32(record+kPalette)&0xffffffu)==kPaletteBuffer+(0x0cu+group*3u)*32u){
                    preferred=Ram16(record+kCharacter);
                    preferredPick=Ram8(record+0x220u)&1u;
                }
            }
            if(preferredPick>=2u||ChoosingMatchPalette(side,preferredPick,preferred)<0)continue;
        }
        auto* row=colors+bank*16;
        // Both players can select Cyclops with different costumes.
        // Only the verified live owner of this BODY bank is eligible.
        // The native intro temporarily darkens all 15 pens, so ordinary
        // pen matching cannot recognize the row until the lighting ends.
        if(!results&&!auxiliary&&expected==0u&&preferred==0x02u&&
           Ram8(kFight)<kFighting){
            const int choice=ChoosingMatchPalette(side,preferredPick,preferred);
            const auto* p=catalog.Get(2u,0u);
            const auto* k=catalog.Get(2u,1u);
            const auto* wanted=choice>=0?catalog.Get(2u,unsigned(choice)):nullptr;
            if(p&&k&&wanted&&ApplyCyclopsIntroShade(row,*p,*k,*wanted))continue;
        }
        Candidate best;
        for(unsigned team=0;team<2;++team){
            if(!(joined&(1u<<team))||(!auxiliary&&team!=side))continue;
            for(unsigned pick=0;pick<2;++pick){
                const unsigned id=g_paletteTeam[team][pick];
                if(!auxiliary&&(pick!=preferredPick||id!=preferred))continue;
                const int accepted=ChoosingMatchPalette(team,pick,id);
                if(!Catalog::ValidId(id)||accepted<0)continue;
                const unsigned choice=unsigned(accepted);
                const auto* p=catalog.Get(id,0);const auto* k=catalog.Get(id,1);
                const auto* wanted=catalog.Get(id,choice);
                if(!p||!k||!wanted)continue;
                const bool owner=!auxiliary&&preferred==id;
                const auto match=MatchAnimationRow(row,*p,*k,expected);
                // Do not use a partial color match to infer ownership of
                // another fighter or a shared/auxiliary palette bank.
                if(!AnimationRowRecognized(match,!owner))continue;
                if(auxiliary&&match.distinct<4u)continue;
                const unsigned score=match.matches*2u+unsigned(owner);
                const unsigned prior=best.match.matches*2u+unsigned(best.owner);
                if(!best.wanted||score>prior){
                    best={match,wanted,id,team,choice,owner,false};
                }else if(score==prior&&(best.id!=id||best.side!=team)&&
                         best.wanted->pens!=wanted->pens)best.ambiguous=true;
            }
        }
        // Cyclops's jacket sequence may reorder the body pens rather
        // than move an entire native row. A recognizable costume ramp
        // during the intro is additional evidence, not a general tint.
        bool jacket=false;
        if(Ram8(kFight)<kFighting && (!best.wanted || best.match.matches<15u)){
            const Slot *wanted=nullptr,*originalP=nullptr,*originalK=nullptr;
            bool ambiguous=false;
            for(unsigned team=0;team<2;++team){
                if(!(joined&(1u<<team))||(!auxiliary&&team!=side))continue;
                for(unsigned pick=0;pick<2;++pick){
                    if(g_paletteTeam[team][pick]!=0x02u)continue;
                    if(!auxiliary&&(preferred!=0x02u||pick!=preferredPick))continue;
                    const int accepted=ChoosingMatchPalette(team,pick,2u);
                    if(accepted<0)continue;
                    const auto* slot=catalog.Get(2,unsigned(accepted));
                    if(!slot)continue;
                    if(wanted&&wanted->pens!=slot->pens)ambiguous=true;
                    wanted=slot;originalP=catalog.Get(2,0);originalK=catalog.Get(2,1);
                }
            }
            if(wanted&&originalP&&originalK&&!ambiguous&&
               (!best.wanted||best.id==0x02u))
                jacket=RecolorCostumeRamp(row,*originalP,*originalK,*wanted);
        }
        if(!jacket&&best.wanted&&!best.ambiguous){
            ApplyAnimationRow(row,best.match,*best.wanted);
        }else if(!jacket&&!auxiliary&&preferred!=0xffffu){
            // Bounded, opt-in evidence for animation-specific palettes not
            // present in the catalog. Log the real upload, not guessed RGB.
            static const bool trace=std::getenv("XMVSF_PALETTE_TRACE")!=nullptr;
            if(trace){
                static std::array<uint64_t,256> seen{};
                static unsigned count=0;
                uint64_t key=1469598103934665603ull;
                for(unsigned pen=0;pen<15;++pen)key=(key^(row[pen]&0xfffu))*1099511628211ull;
                key=(key^preferred^uint64_t(bank<<8))*1099511628211ull;
                bool known=false;
                for(unsigned i=0;i<count;++i)if(seen[i]==key)known=true;
                if(!known&&count<seen.size()){
                    seen[count++]=key;
                    std::fprintf(stderr,"XMVSF ANIMATION_PALETTE_UNMATCHED phase=%02X P%u id=%04X bank=%02X source=%06X pens=",
                        unsigned(Ram8(kFight)),side+1,preferred,bank,unsigned(upload.source));
                    for(unsigned pen=0;pen<16;++pen)std::fprintf(stderr," %03X",unsigned(row[pen]&0xfffu));
                    std::fprintf(stderr,"\n");
                }
            }
        }
    }
}

void ApplySelectionPalettes(Machine& machine) {
    native_video::paletteUploadFilter=machine.video.hudShock?&TransformSelectionPalette:nullptr;
}

void RegisterChoosing() {
    AddHook(HookAt(0x00B1E8), "Chosen", Chosen);
    TheGame().features.push_back({"hidden_characters", "Game", "Hidden characters",
                                  "The hidden character with no code: hold Start as you choose Ryu for Akuma. (Start held as you "
                                  "choose Chun-Li gives her Street Fighter Alpha look, as on the board.)"});
}

} // namespace cps2recomp
