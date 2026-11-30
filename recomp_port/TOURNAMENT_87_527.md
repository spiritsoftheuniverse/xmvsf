# TEST 87.527 — Options and Tournament knockdown port

Both options persist via the existing feature API. Stun bar remains on by
default (xmvsf_hide_stun=0), independent of Tournament, which defaults off.
The previous 5..7 visible sprite-pen occlusion and reveal remain unchanged.

Tournament uses the 87.327 FBNeo confirmed-heavy state machine, adapted to
guest-order RAM (not FBNeo word-swapped memory) and routed Button bits 4..9.
It runs after the native frame, before training/mode processing, and stores
the per-victim history in the recomp's own save state. OFF bypasses it and
clears the history. Charlie's extra HK severe rule is removed from both
the active-FS and fallback paths; ordinary severe HP->HK/grounded heavy
rules remain and Charlie native air HP stays protected. Sabretooth/Cammy HP
and native Cyclops slam/Drill Claw protections remain.

The 87.223 recorded Storm fallback is used as a fixed reference, not
re-learned from potentially host-modified RAM. This is the independent
Tournament knockdown overlay, NOT V4's separately installed dizzy collision/
ground defense ROM modifications, dash/relaunch observers, DHC or Double
Feature. Those require their own Europe 961004 evidence. No ROM opcode edits.
Old save states may be incompatible because the deterministic history is new.
Windows build, input/hit parity and live matches remain unverified.
